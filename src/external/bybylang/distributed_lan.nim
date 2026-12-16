## LAN groups: synchronous data-parallel work across machines on one network.
##
## A coordinator listens on a TCP port and workers on other machines join it,
## each with a share of the work, such as its batch rows. In each round the
## coordinator posts one payload to every worker, does its own share, then
## gathers the replies:
##
## ```nim
## let group = listenLan("29517", "trainer/1", localShare = 16)
## discard group.admitWorkers(setup, wait = 1)   # blocks until a worker joins
## for member in group.workers: discard group.postWork(member.id, payloadFor(member))
## computeLocalShare()
## for reply in group.gatherReplies(): merge(reply)
## group.closeLan(finished = true)
## ```
##
## A worker calls `serveLan` with a handler for the setup payload it receives
## when it joins and a handler that answers each posted payload. Workers can
## join between rounds and can leave at any time: a lost worker's reply comes
## back as `lanLost`, and the group continues without it. A worker reconnects
## by itself while the coordinator is unreachable or restarting.
## `interleaveShares` spreads rows over the members in proportion to their
## shares. `LanWriter` and `LanReader` encode payload numbers, text and arrays,
## and `addArrayInto` adds a scaled float32 array, for example to average
## gradients.
##
## Messages are framed TCP without encryption or authentication, so run groups
## on a trusted network.

import std/[math, monotimes, nativesockets, net, os, strutils]
import ./probe
when defined(posix):
  from std/posix import TPollfd, Tnfds, POLLIN, POLLOUT, poll, SO_SNDBUF, SO_RCVBUF

when cpuEndian != littleEndian:
  {.error: "LAN groups encode messages for little-endian hosts".}

const
  LanDefaultPort* = 29517
  LanDefaultTimeoutMs* = 600_000
    ## Longest wait for progress on a worker's reply.
  LanProtocol = 1'u32
  LanMagic = 0x4E414C42'u32  # "BLAN" in little-endian byte order
  LanHeaderBytes = 32        # magic u32, kind u8, 3 zero bytes, size u64, tag u64, value f64
  LanHandshakeMs = 60_000
  LanCloseMs = 5_000
  LanSocketBuffer = 4 shl 20
  LanTextLimit = 1 shl 16
  LanMessageLimit = 1'i64 shl 32
  LanTcpLevel = 6            # IPPROTO_TCP

type
  LanError* = object of IOError
    ## A peer left, timed out or broke the protocol.
  LanRefused* = object of LanError
    ## The join was refused, because the protocol, the application or the
    ## setup does not match. Joining again cannot succeed.
  LanTaskRejected* = object of CatchableError
    ## Raised by a worker's work handler to decline one payload. The
    ## coordinator gets the message as a `lanRejected` reply and the worker
    ## stays in the group.

  LanMember* = object
    ## A worker in a group. The coordinator itself is not a member.
    id*: int          ## unique for each connection, from 1
    share*: int       ## work units the worker takes each round, such as batch rows
    host*: string     ## host name the worker reported
    address*: string  ## IP address of its connection
    backend*: string  ## backend the worker reported
    build*: string    ## build identifier the worker reported

  LanReplyStatus* = enum
    lanResult    ## the work handler answered
    lanRejected  ## the work handler raised LanTaskRejected
    lanLost      ## the worker failed, left or timed out, and was dropped

  LanReply* = object
    member*: int
    status*: LanReplyStatus
    payload*: string         ## the answer, the rejection message, or why the worker was lost
    workerSeconds*: float64  ## time the worker's handler took
    seconds*: float64        ## time from postWork to the complete reply

  LanLog* = proc(line: string) {.closure.}
  LanSetup* = proc(member: LanMember): string {.closure.}
    ## Coordinator: builds the setup payload for a joining worker.
  LanWorkerSetup* = proc(member: int; payload: string) {.closure.}
    ## Worker: applies the coordinator's setup payload. Raise to refuse it.
  LanWork* = proc(payload: string): string {.closure.}
    ## Worker: answers one posted payload.

  LanKind = enum
    msgHello = 1, msgSetup, msgReady, msgWork, msgResult, msgRejected,
    msgStop, msgFatal, msgRefused

  LanFrame = object
    kind: LanKind
    tag: uint64
    value: float64
    payload: string

  LanPeer = ref object
    socket: Socket
    member: LanMember
    pending: bool
    round: uint64
    posted: MonoTime

  LanGroup* = ref object
    ## The coordinator side of a LAN group.
    server: Socket
    app, build, bindHost: string
    port: Port
    peers: seq[LanPeer]
    nextId: int
    round: uint64
    localShare*: int    ## work units the coordinator takes each round
    timeoutMs*: int     ## longest wait for progress on a reply; negative waits forever
    maxMessage*: int64  ## largest reply accepted, in bytes
    logger*: LanLog     ## receives the group's "[lan]" lines; nil is quiet

  LanWriter* = object
    ## Builds a payload. Numbers are stored in little-endian byte order.
    data*: string

  LanReader* = object
    ## Reads a payload built with LanWriter. A short or malformed payload
    ## raises LanError.
    data: string
    pos: int

# ── Payload encoding ─────────────────────────────────────────────────────────

proc putBytes*(w: var LanWriter; source: pointer; size: int) =
  if size < 0:
    raise newException(ValueError, "Negative LAN byte count")
  if size == 0: return
  let at = w.data.len
  w.data.setLen(at + size)
  copyMem(addr w.data[at], source, size)

proc put*[T: SomeNumber](w: var LanWriter; value: T) =
  w.putBytes(unsafeAddr value, sizeof(T))

proc putText*(w: var LanWriter; text: string) =
  if text.len > int(high(uint32)):
    raise newException(ValueError, "LAN text is too long")
  w.put(uint32(text.len))
  if text.len > 0: w.putBytes(unsafeAddr text[0], text.len)

proc putArray*[T: SomeNumber](w: var LanWriter; values: openArray[T]) =
  ## Writes the value count, then the values.
  w.put(uint64(values.len))
  if values.len > 0: w.putBytes(unsafeAddr values[0], values.len * sizeof(T))

proc initLanReader*(data: sink string): LanReader =
  LanReader(data: data)

proc remaining*(r: LanReader): int = r.data.len - r.pos

proc mark*(r: LanReader): int =
  ## The read position, for `rewind`.
  r.pos

proc rewind*(r: var LanReader; mark: int) =
  if mark < 0 or mark > r.data.len:
    raise newException(ValueError, "Invalid LAN reader position")
  r.pos = mark

proc need(r: LanReader; size: int) =
  if size < 0 or size > r.data.len - r.pos:
    raise newException(LanError, "Truncated LAN message")

proc take*[T: SomeNumber](r: var LanReader; _: typedesc[T]): T =
  r.need(sizeof(T))
  copyMem(addr result, unsafeAddr r.data[r.pos], sizeof(T))
  r.pos += sizeof(T)

proc takeText*(r: var LanReader; limit = LanTextLimit): string =
  let size = r.take(uint32)
  if size > uint32(max(limit, 0)):
    raise newException(LanError, "LAN text field exceeds " & $limit & " bytes")
  r.need(int(size))
  result = r.data.substr(r.pos, r.pos + int(size) - 1)
  r.pos += int(size)

proc takeCount(r: var LanReader; size, limit: int): int =
  let count = r.take(uint64)
  if count > uint64(max(limit, 0)) or count > uint64(r.remaining div size):
    raise newException(LanError, "LAN array of " & $count & " values exceeds the message or the limit")
  int(count)

proc takeArray*[T: SomeNumber](r: var LanReader; _: typedesc[T]; limit = high(int)): seq[T] =
  ## Reads an array of at most `limit` values.
  let count = r.takeCount(sizeof(T), limit)
  result = newSeq[T](count)
  if count > 0: copyMem(addr result[0], unsafeAddr r.data[r.pos], count * sizeof(T))
  r.pos += count * sizeof(T)

proc takeArrayInto*[T: SomeNumber](r: var LanReader; target: var openArray[T]) =
  ## Reads an array of exactly `target.len` values into `target`.
  let count = r.takeCount(sizeof(T), target.len)
  if count != target.len:
    raise newException(LanError, "LAN array has " & $count & " values, expected " & $target.len)
  if count > 0: copyMem(addr target[0], unsafeAddr r.data[r.pos], count * sizeof(T))
  r.pos += count * sizeof(T)

proc skipArray*[T: SomeNumber](r: var LanReader; _: typedesc[T]; count: int) =
  ## Checks that the next array has exactly `count` values and steps over it.
  let found = r.takeCount(sizeof(T), count)
  if found != count:
    raise newException(LanError, "LAN array has " & $found & " values, expected " & $count)
  r.pos += count * sizeof(T)

proc addArrayInto*(r: var LanReader; target: var openArray[float32]; scale: float32) =
  ## Adds `scale` times the next float32 array, of exactly `target.len`
  ## values, to `target`.
  let count = r.takeCount(sizeof(float32), target.len)
  if count != target.len:
    raise newException(LanError, "LAN array has " & $count & " values, expected " & $target.len)
  var chunk: array[1024, float32]
  var done = 0
  while done < count:
    let size = min(chunk.len, count - done)
    copyMem(addr chunk[0], unsafeAddr r.data[r.pos + done * sizeof(float32)], size * sizeof(float32))
    for i in 0 ..< size: target[done + i] += scale * chunk[i]
    done += size
  r.pos += count * sizeof(float32)

proc finish*(r: LanReader) =
  ## Raises unless the whole payload was read.
  if r.pos != r.data.len:
    raise newException(LanError, "LAN message has " & $(r.data.len - r.pos) & " unexpected bytes")

# ── Framed, non-blocking transport ───────────────────────────────────────────

proc lanEcho(line: string) = echo line

proc secondsSince(start: MonoTime): float64 =
  float64(getMonoTime().ticks - start.ticks) * 1e-9

proc waitReady(fd: SocketHandle; write: bool; timeoutMs: int): bool =
  ## True once `fd` can be read (or written) without blocking, false after
  ## `timeoutMs`; a negative timeout waits forever.
  when defined(posix):
    var request = TPollfd(fd: cint(fd), events: (if write: POLLOUT else: POLLIN))
    let ready = poll(addr request, Tnfds(1), cint(timeoutMs))
    if ready < 0:
      let error = osLastError()
      if error.int32 == EINTR: return true
      raise newException(LanError, "poll failed: " & osErrorMsg(error))
    ready > 0
  else:
    raise newException(LanError, "LAN groups need a POSIX system such as macOS or Linux")

proc sendAll(fd: SocketHandle; data: pointer; size, timeoutMs: int) =
  ## `timeoutMs` bounds each wait for progress, so a slow but steady transfer
  ## does not time out.
  when defined(posix):
    let bytes = cast[ptr UncheckedArray[byte]](data)
    var sent = 0
    while sent < size:
      let n = send(fd, addr bytes[sent], size - sent, MSG_NOSIGNAL)
      if n > 0:
        sent += n
        continue
      let error = osLastError()
      if n < 0 and error.int32 in [EAGAIN, EWOULDBLOCK, EINTR]:
        if not waitReady(fd, true, timeoutMs):
          raise newException(LanError, "The peer accepted no data for " & $(timeoutMs div 1000) & " s")
      else:
        raise newException(LanError, "The connection failed while sending: " & osErrorMsg(error))
  else:
    raise newException(LanError, "LAN groups need a POSIX system such as macOS or Linux")

proc recvAll(fd: SocketHandle; data: pointer; size, timeoutMs: int) =
  when defined(posix):
    let bytes = cast[ptr UncheckedArray[byte]](data)
    var got = 0
    while got < size:
      let n = recv(fd, addr bytes[got], size - got, 0)
      if n > 0:
        got += n
        continue
      if n == 0:
        raise newException(LanError, "The peer closed the connection")
      let error = osLastError()
      if error.int32 in [EAGAIN, EWOULDBLOCK, EINTR]:
        if not waitReady(fd, false, timeoutMs):
          raise newException(LanError, "No data from the peer for " & $(timeoutMs div 1000) & " s")
      else:
        raise newException(LanError, "The connection failed: " & osErrorMsg(error))
  else:
    raise newException(LanError, "LAN groups need a POSIX system such as macOS or Linux")

proc sendFrame(socket: Socket; kind: LanKind; payload = ""; tag = 0'u64; value = 0.0;
               timeoutMs = LanDefaultTimeoutMs) =
  var header: array[LanHeaderBytes, byte]
  let magic = LanMagic
  let size = uint64(payload.len)
  copyMem(addr header[0], unsafeAddr magic, sizeof(magic))
  header[4] = byte(ord(kind))
  copyMem(addr header[8], unsafeAddr size, sizeof(size))
  copyMem(addr header[16], unsafeAddr tag, sizeof(tag))
  copyMem(addr header[24], unsafeAddr value, sizeof(value))
  let fd = socket.getFd()
  sendAll(fd, addr header[0], header.len, timeoutMs)
  if payload.len > 0: sendAll(fd, unsafeAddr payload[0], payload.len, timeoutMs)

proc receiveFrame(socket: Socket; timeoutMs: int; limit: int64): LanFrame =
  var header: array[LanHeaderBytes, byte]
  let fd = socket.getFd()
  recvAll(fd, addr header[0], header.len, timeoutMs)
  var magic: uint32
  var size: uint64
  copyMem(addr magic, addr header[0], sizeof(magic))
  copyMem(addr size, addr header[8], sizeof(size))
  copyMem(addr result.tag, addr header[16], sizeof(result.tag))
  copyMem(addr result.value, addr header[24], sizeof(result.value))
  let kind = int(header[4])
  if magic != LanMagic or header[5] != 0 or header[6] != 0 or header[7] != 0 or
      kind < ord(LanKind.low) or kind > ord(LanKind.high):
    raise newException(LanError, "The peer does not speak the BybyLang LAN protocol")
  if size > uint64(limit):
    raise newException(LanError, "A LAN message of " & $size & " bytes exceeds the " &
                                 $limit & "-byte limit")
  result.kind = LanKind(kind)
  result.payload = newString(int(size))
  if size > 0: recvAll(fd, addr result.payload[0], int(size), timeoutMs)

proc configureSocket(socket: Socket) =
  ## No Nagle delay, dead-peer detection, no SIGPIPE, large buffers, non-blocking.
  socket.setSockOpt(OptNoDelay, true, level = LanTcpLevel.cint)
  socket.setSockOpt(OptKeepAlive, true)
  let fd = socket.getFd()
  when defined(posix):
    when defined(macosx):
      # Accepted sockets do not inherit the option net.newSocket sets.
      setSockOptInt(fd, SOL_SOCKET, SO_NOSIGPIPE, 1)
    for option in [SO_SNDBUF, SO_RCVBUF]:
      try: setSockOptInt(fd, SOL_SOCKET, option, LanSocketBuffer)
      except OSError: discard
    when defined(macosx) or defined(linux):
      # Probe a silent peer after 20 s and drop it after 6 missed probes 5 s apart.
      const tuning = when defined(macosx): [(0x10, 20), (0x101, 5), (0x102, 6)]
                     else: [(4, 20), (5, 5), (6, 6)]
      for (option, value) in tuning:
        try: setSockOptInt(fd, LanTcpLevel, option, value)
        except OSError: discard
  fd.setBlocking(false)

proc notify(socket: Socket; kind: LanKind; message: string) =
  ## Best effort: tells the peer why the connection ends.
  try: socket.sendFrame(kind, message, timeoutMs = LanCloseMs)
  except CatchableError: discard

proc closeWithNotice(socket: Socket; kind: LanKind; message: string) =
  socket.notify(kind, message)
  try: socket.close()
  except CatchableError: discard

proc parsePort(text, endpoint: string; allowZero: bool): Port =
  var value: int
  try:
    value = parseInt(text.strip())
  except ValueError:
    raise newException(ValueError, "Invalid port in LAN endpoint " & endpoint)
  if value < (if allowZero: 0 else: 1) or value > 65535:
    raise newException(ValueError, "Invalid port in LAN endpoint " & endpoint)
  Port(value)

proc listenEndpoint(endpoint: string): tuple[host: string, port: Port] =
  ## "PORT", ":PORT" or "HOST:PORT"; without a host, every interface listens.
  let text = endpoint.strip()
  if text.len == 0: return ("", Port(LanDefaultPort))
  let split = text.rfind(':')
  if split < 0: return ("", parsePort(text, endpoint, true))
  (text[0 ..< split], parsePort(text[split + 1 .. ^1], endpoint, true))

proc joinEndpoint(endpoint: string): tuple[host: string, port: Port] =
  ## "HOST" or "HOST:PORT".
  let text = endpoint.strip()
  let split = text.rfind(':')
  result = if split < 0: (text, Port(LanDefaultPort))
           else: (text[0 ..< split], parsePort(text[split + 1 .. ^1], endpoint, false))
  if result.host.len == 0:
    raise newException(ValueError, "The LAN endpoint needs the coordinator's host: " & endpoint)

# ── Coordinator ──────────────────────────────────────────────────────────────

proc say(group: LanGroup; line: string) =
  if group.logger != nil: group.logger(line)

proc lanAddress*(group: LanGroup): string =
  ## The HOST:PORT that workers on the network use to join.
  var host = group.bindHost
  if host.len == 0 or host == "0.0.0.0":
    try: host = $getPrimaryIPAddr()
    except CatchableError: host = getHostname()
  host & ":" & $int(group.port)

proc workers*(group: LanGroup): seq[LanMember] =
  ## The workers in the group, in the order they joined.
  for peer in group.peers: result.add(peer.member)

proc len*(group: LanGroup): int =
  ## The number of workers in the group.
  group.peers.len

proc shares*(group: LanGroup): seq[int] =
  ## The coordinator's share followed by each worker's, in `workers` order.
  result.add(group.localShare)
  for peer in group.peers: result.add(peer.member.share)

proc totalShare*(group: LanGroup): int =
  result = group.localShare
  for peer in group.peers: result += peer.member.share

proc listenLan*(endpoint, app: string; localShare: int; timeoutMs = LanDefaultTimeoutMs;
                build = ""; logger: LanLog = nil): LanGroup {.apiHooked.} =
  ## Starts a group that workers running the same `app` can join.
  ## `endpoint` is "PORT", ":PORT" or "HOST:PORT"; without a host, every
  ## interface listens, and port 0 picks a free port. Group messages go to
  ## `logger`, or to stdout when it is nil. A worker whose `build` differs is
  ## admitted with a warning.
  if app.len == 0 or app.len > LanTextLimit:
    raise newException(ValueError, "A LAN group needs an application name")
  if localShare < 0:
    raise newException(ValueError, "The coordinator's share must not be negative")
  let (host, port) = listenEndpoint(endpoint)
  result = LanGroup(app: app, build: build, bindHost: host, port: port, localShare: localShare,
                    timeoutMs: timeoutMs, maxMessage: LanMessageLimit,
                    logger: if logger == nil: LanLog(lanEcho) else: logger)
  let server = newSocket(buffered = false)
  try:
    server.setSockOpt(OptReuseAddr, true)
    server.bindAddr(port, host)
    server.listen()
    result.port = server.getLocalAddr()[1]
    server.getFd().setBlocking(false)
  except OSError as error:
    server.close()
    raise newException(LanError, "Cannot listen on " & (if host.len > 0: host else: "0.0.0.0") &
                                 ":" & $int(port) & ": " & error.msg)
  result.server = server
  result.say("[lan] Listening on " & (if host.len > 0: host else: "0.0.0.0") & ":" &
             $int(result.port) & " for " & app & " workers; they join " & result.lanAddress)

proc handshake(group: LanGroup; socket: Socket; address: string; setup: LanSetup): LanPeer =
  let hello = socket.receiveFrame(LanHandshakeMs, 1 shl 20)
  if hello.kind != msgHello:
    raise newException(LanError, "it sent no join request")
  var request = initLanReader(hello.payload)
  let protocol = request.take(uint32)
  if protocol != LanProtocol:
    raise newException(LanRefused, "it speaks LAN protocol " & $protocol & ", this coordinator " &
                                   $LanProtocol)
  let app = request.takeText()
  let share = request.take(int64)
  let backend = request.takeText()
  let host = request.takeText()
  let build = request.takeText()
  request.finish()
  if app != group.app:
    raise newException(LanRefused, "it runs " & app & ", this coordinator runs " & group.app)
  if share < 1 or share > int64(int32.high):
    raise newException(LanRefused, "its share " & $share & " is not a positive 32-bit count")
  inc group.nextId
  let member = LanMember(id: group.nextId, share: int(share), host: host, address: address,
                         backend: backend, build: build)
  socket.sendFrame(msgSetup, setup(member), tag = uint64(member.id), timeoutMs = LanHandshakeMs)
  let ready = socket.receiveFrame(LanHandshakeMs, 1 shl 20)
  case ready.kind
  of msgReady: discard
  of msgRefused, msgFatal:
    raise newException(LanError, "it could not use the setup: " & ready.payload)
  else:
    raise newException(LanError, "it did not confirm the setup")
  LanPeer(socket: socket, member: member)

proc admitWorkers*(group: LanGroup; setup: LanSetup; wait = 0): seq[LanMember] {.apiHooked.} =
  ## Admits the workers waiting to join, sending each the payload `setup`
  ## returns for it, and returns them. With `wait > 0`, first blocks until at
  ## least `wait` workers are in the group.
  if group.server == nil:
    raise newException(LanError, "The LAN group is closed")
  var announced = false
  while true:
    let short = group.peers.len < wait
    if short and not announced:
      group.say("[lan] Waiting for " & $(wait - group.peers.len) & " more worker(s) to join " &
                group.lanAddress)
      announced = true
    if not waitReady(group.server.getFd(), false, if short: -1 else: 0):
      if short: continue
      return
    var client: Socket
    var address = ""
    try:
      group.server.acceptAddr(client, address, flags = {})
    except OSError:
      continue  # The connection went away before it was accepted.
    try:
      configureSocket(client)
      let peer = group.handshake(client, address, setup)
      group.peers.add(peer)
      result.add(peer.member)
      let m = peer.member
      var line = "[lan] Worker " & $m.id & " joined from " & m.host & " (" & address & ") share=" & $m.share
      if m.backend.len > 0: line.add(" backend=" & m.backend)
      group.say(line)
      if group.build.len > 0 and m.build.len > 0 and m.build != group.build:
        group.say("[lan] Worker " & $m.id & " runs build " & m.build & "; this coordinator runs " &
                  group.build)
    except LanRefused as error:
      group.say("[lan] Refused a worker from " & address & ": " & error.msg)
      closeWithNotice(client, msgRefused, error.msg)
    except CatchableError as error:
      group.say("[lan] A worker from " & address & " could not join: " & error.msg)
      closeWithNotice(client, msgFatal, error.msg)

proc findPeer(group: LanGroup; member: int): LanPeer =
  for peer in group.peers:
    if peer.member.id == member: return peer
  raise newException(KeyError, "No LAN worker " & $member & " in the group")

proc dropPeer(group: LanGroup; peer: LanPeer; reason: string; kind = msgFatal) =
  let index = group.peers.find(peer)
  if index < 0: return
  group.peers.delete(index)
  group.say("[lan] Dropped worker " & $peer.member.id & " (" & peer.member.host & "): " & reason)
  closeWithNotice(peer.socket, kind, reason)

proc postWork*(group: LanGroup; member: int; payload: string): bool {.apiHooked.} =
  ## Sends this round's payload to a worker. Returns false, and drops the
  ## worker, when the connection fails. Each worker holds one posted payload
  ## until `gatherReplies` collects its reply.
  let peer = group.findPeer(member)
  if peer.pending:
    raise newException(ValueError, "LAN worker " & $member & " already holds a posted payload")
  inc group.round
  try:
    peer.socket.sendFrame(msgWork, payload, tag = group.round, timeoutMs = group.timeoutMs)
  except LanError as error:
    group.dropPeer(peer, error.msg)
    return false
  peer.pending = true
  peer.round = group.round
  peer.posted = getMonoTime()
  true

proc gatherReplies*(group: LanGroup): seq[LanReply] {.apiHooked.} =
  ## Waits for the reply to every posted payload and returns them in
  ## `workers` order. A worker that fails, leaves or makes no progress for
  ## `timeoutMs` is dropped and reported as `lanLost`.
  let peers = group.peers
  for peer in peers:
    if not peer.pending: continue
    var reply = LanReply(member: peer.member.id)
    try:
      var frame = peer.socket.receiveFrame(group.timeoutMs, group.maxMessage)
      case frame.kind
      of msgResult, msgRejected:
        if frame.tag != peer.round:
          raise newException(LanError, "it answered round " & $frame.tag & " instead of " & $peer.round)
        reply.status = if frame.kind == msgResult: lanResult else: lanRejected
        reply.payload = move(frame.payload)
        if frame.value.classify in {fcNormal, fcSubnormal, fcZero} and frame.value >= 0:
          reply.workerSeconds = frame.value
      of msgFatal:
        raise newException(LanError, "it failed: " & frame.payload)
      of msgRefused:
        raise newException(LanError, "it left: " & frame.payload)
      else:
        raise newException(LanError, "it sent an unexpected message")
      peer.pending = false
      reply.seconds = secondsSince(peer.posted)
    except LanError as error:
      reply.status = lanLost
      reply.payload = error.msg
      group.dropPeer(peer, error.msg)
    result.add(reply)

proc dropWorker*(group: LanGroup; member: int; reason: string; refuse = false) {.apiHooked.} =
  ## Removes a worker from the group. A refused worker exits instead of
  ## joining again.
  group.dropPeer(group.findPeer(member), reason, if refuse: msgRefused else: msgFatal)

proc closeLan*(group: LanGroup; finished = true) {.apiHooked.} =
  ## Ends the group. When `finished`, the workers exit; otherwise they wait
  ## for a coordinator on the same endpoint and join it.
  for peer in group.peers:
    closeWithNotice(peer.socket, if finished: msgStop else: msgFatal,
                    if finished: "" else: "The coordinator stopped before finishing")
  group.peers.setLen(0)
  if group.server != nil:
    try: group.server.close()
    except CatchableError: discard
    group.server = nil

proc interleaveShares*(shares: openArray[int]): seq[int] {.apiHooked.} =
  ## Assigns `sum(shares)` rows to owners and returns each row's owner index.
  ## Every owner gets exactly its share, spread evenly through the rows
  ## (Sainte-Laguë order), so leading rows of one kind split in proportion.
  var total = 0
  for share in shares:
    if share < 0:
      raise newException(ValueError, "Shares must not be negative")
    total += share
  result = newSeq[int](total)
  var given = newSeq[int](shares.len)
  for row in 0 ..< total:
    var best = -1
    for i, share in shares:
      if given[i] >= share: continue
      # Smallest (2 * given + 1) / share, compared without division.
      if best < 0 or (2 * given[i] + 1) * shares[best] < (2 * given[best] + 1) * share:
        best = i
    result[row] = best
    inc given[best]

# ── Worker ───────────────────────────────────────────────────────────────────

proc serveSession(socket: Socket; hello: string; setup: LanWorkerSetup; work: LanWork;
                  say: LanLog; address: string): bool =
  ## One connection to the coordinator. True when the coordinator finished.
  socket.sendFrame(msgHello, hello, timeoutMs = LanHandshakeMs)
  # The coordinator admits workers between rounds, so its answer can take a while.
  let joined = socket.receiveFrame(-1, LanMessageLimit)
  case joined.kind
  of msgSetup: discard
  of msgRefused:
    raise newException(LanRefused, "The coordinator refused this worker: " & joined.payload)
  of msgFatal:
    raise newException(LanError, "The coordinator could not admit this worker: " & joined.payload)
  else:
    raise newException(LanError, "The coordinator sent no setup")
  let member = int(joined.tag)
  try:
    setup(member, joined.payload)
  except CatchableError as error:
    socket.notify(msgRefused, error.msg)
    raise newException(LanRefused, "This worker cannot use the coordinator's setup: " & error.msg)
  socket.sendFrame(msgReady, timeoutMs = LanHandshakeMs)
  say("[lan-worker] Joined " & address & " as worker " & $member)
  while true:
    let frame = socket.receiveFrame(-1, LanMessageLimit)
    case frame.kind
    of msgWork:
      let started = getMonoTime()
      var answer = ""
      var rejection = ""
      var rejected = false
      try:
        answer = work(frame.payload)
      except LanTaskRejected as error:
        rejected = true
        rejection = error.msg
      except CatchableError as error:
        socket.notify(msgFatal, error.msg)
        raise
      let seconds = secondsSince(started)
      if rejected:
        socket.sendFrame(msgRejected, rejection, tag = frame.tag, value = seconds)
      else:
        socket.sendFrame(msgResult, answer, tag = frame.tag, value = seconds)
    of msgStop:
      say("[lan-worker] The coordinator finished")
      return true
    of msgFatal:
      say("[lan-worker] " & (if frame.payload.len > 0: frame.payload else: "The coordinator stopped") &
          "; joining again when it restarts")
      return false
    of msgRefused:
      raise newException(LanRefused, "The coordinator removed this worker: " & frame.payload)
    else:
      raise newException(LanError, "The coordinator sent an unexpected message")

proc serveLan*(endpoint, app: string; share: int; setup: LanWorkerSetup; work: LanWork;
               backend = ""; build = ""; reconnectMs = 2_000; logger: LanLog = nil) {.apiHooked.} =
  ## Joins the coordinator at `endpoint` ("HOST" or "HOST:PORT") as a worker
  ## with `share` work units each round, and serves it until it finishes.
  ## `setup` receives the member id and the coordinator's setup payload, and
  ## `work` answers each posted payload; raise LanTaskRejected to decline one.
  ## While the coordinator is unreachable or restarting, the worker tries again
  ## every `reconnectMs`. Raises LanRefused when the join is refused. Another
  ## exception from a handler tells the coordinator, then propagates.
  let say = if logger == nil: LanLog(lanEcho) else: logger
  let (host, port) = joinEndpoint(endpoint)
  if share < 1:
    raise newException(ValueError, "A LAN worker needs a positive share")
  let address = host & ":" & $int(port)
  var hello: LanWriter
  hello.put(LanProtocol)
  hello.putText(app)
  hello.put(int64(share))
  hello.putText(backend)
  hello.putText(getHostname())
  hello.putText(build)
  var waiting = false
  while true:
    let socket = newSocket(buffered = false)
    var connected = false
    try:
      socket.connect(host, port, timeout = LanHandshakeMs)
      configureSocket(socket)
      connected = true
    except CatchableError as error:
      if not waiting:
        say("[lan-worker] Waiting for the coordinator at " & address & ": " & error.msg)
        waiting = true
    if connected:
      waiting = false
      var finished = false
      try:
        finished = serveSession(socket, hello.data, setup, work, say, address)
      except LanRefused:
        socket.close()
        raise
      except LanError as error:
        say("[lan-worker] Lost the coordinator: " & error.msg & "; joining again")
      except CatchableError:
        socket.close()
        raise
      if finished:
        socket.close()
        return
    try: socket.close()
    except CatchableError: discard
    sleep(reconnectMs)

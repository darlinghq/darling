# The protocol of com.apple.audio.audiohald

Copyright (C) 2027 Lê Đình Quốc Hưng (@bobbyshop-vui)

On macOS, programs reach audio devices through a service, `com.apple.audio.audiohald`. Darling's own CoreAudio does not
need one: it talks to the sound server of Linux inside each program. The CoreAudio of a simulator runtime does, because it
is Apple's and only knows this service. CoreSimulator looks the service up on the host and gives its port to the
simulated device when that boots. `coreaudiod` is that service: it answers with the devices of Darling's CoreAudio.

## How this was found

Everything here comes from black-box observation of the unmodified visionOS 26.5 simulator runtime (Xcode 26.5) in
Darling, no binary was disassembled or decompiled:

- the messages that arrive at a service of our own, and which public call of a test program (`AudioObjectGetPropertyData`,
  `AudioDeviceStart`, an output unit, ...) makes the client send them, from backtraces of the client;
- what the client does with an answer: the values that the public API returns, and the messages that it logs;
- answers in which one field at a time was changed.

What the names of the requests are on macOS is not known; the names below are ours.

## Messages

Numbers are 32-bit unless stated. A reply has the ID of its request plus 100. Without descriptors it is
`NDR, result, ...`; with descriptors it is `descriptors, NDR, ...` and means success. "Memory" is an out-of-line
descriptor. An *address* is `selector, scope, element` as in `AudioObjectPropertyAddress`. An unknown request is answered
with `MIG_BAD_ID` (-303); the client then tries older versions of some requests (for opening 1010066, 1010062, 1010061,
1010060, 1010037 and 1010000). Objects have the IDs that the public API shows; 1 is the system object.

| ID | Request | Reply |
| --- | --- | --- |
| 1010071 | Open: a send right of the client, memory with the UTF-16 bundle ID; `9, 0, characters, ..., 4` | result |
| 1010002 | Object information: `object` | a port; `class, base class` |
| 1010003 | Create an I/O context: memory with a property list; `size` | `result, object` |
| 1010005 | Create an aggregate device: memory with a property list; `size` | `result, object` |
| 1010006 | Destroy an aggregate device: `object` | none, it is a one-way message |
| 1010010 | Give a context the port of its client: a port; `object` | result |
| 1010059 | Work group of a context: `object` | a port, and no NDR |
| 1010063 | Start a context: the port of the client's I/O thread; `object` | two ports; `size` (see below) |
| 1010012 | Stop a context: `object` | result |
| 1010013 | Has a property: `object, address` | `result, boolean` |
| 1010014 | Is a property settable: `object, address` | `result, boolean` |
| 1010016 | Get a number: `object, address` | `result, number` |
| 1010025 | Get a `Float64`: `object, address` | `result, Float64` |
| 1010026 | Get `Float64`s: `object, address` | memory; `count` |
| 1010019 | Get numbers: `object, address` | memory; `count` |
| 1010020 | Get numbers with a qualifier of numbers: memory; `object, address, count` | memory; `count` |
| 1010021 | Get a string: `object, address` | memory with UTF-16; `characters` |
| 1010027 | Get a property list: `object, address` | memory; `size` |
| 1010015 | Get data: memory with the qualifier; `object, address, qualifier size` | memory; `size` |
| 1010030 | Set a number: `object, address, number` | result |
| 1010046 | Set numbers: memory; `object, address, count` | result |
| 1010029 | Set data: memory with the qualifier, memory with the data; `object, address, qualifier size, data size` | result |
| 1010035 | Listen to a property: `object, address` | none, it is a one-way message |

A property whose type does not fit the request is refused with `nope` (`kAudioHardwareIllegalOperationError`), our own
choice. Properties that have pointers in them, such as the translation of a UID to a device, were not seen in requests: the client
answers them itself.

The service port itself works as the port of every object in the reply to 1010002. A context whose work group is a null
port makes the client ask again and again; a port of a `work_interval` works.

## Aggregate devices and contexts

The client makes a private aggregate device (class `aagg`) of the devices that it wants to use. The property list has
`uid`, `name`, `private`, `master` and `subdevices`, an array with `uid`, and optionally `name`, `channels-in`,
`channels-out` and `drift` for each. The new device has to be in the client's device list (`dev#`); nobody else sees a private one.
Devices and contexts of a client go when the client does.

For I/O the client gets the property list `ioct` of a device and sends it back in 1010003. It looks up one key in
it, `tapautostart`, and does not mind if that is missing; what else is in there is the service's own business. Properties of the context that the client
uses:

| Selector | Type | Meaning |
| --- | --- | --- |
| `fsiz` | number, settable | frames of a cycle |
| `grid`, for the output and the input scope | data | the streams: 56 bytes each, the object ID of the stream, three numbers that may be 0, and an `AudioStreamBasicDescription` |
| `guse`, for the output and the input scope | numbers, settable | one for each stream, 0 if the client does not use it |

## Input and output

The first port in the reply to 1010063 is where the client sends messages when it is done with a cycle. The second one is
a memory entry of `size` bytes that the client maps.

| Offset | Content |
| --- | --- |
| 0x18 | frames of this cycle |
| 0x60 | `AudioTimeStamp` of now |
| 0xa0 | `AudioTimeStamp` of the input |
| 0xe0 | `AudioTimeStamp` of the output |
| 0x120 | four numbers that the client uses for itself |
| 0x4000 | `outputs, size of each output buffer..., inputs, size of each input buffer...` |
| the next multiple of 0x4000 | the output buffers, then the input buffers, each starting at a multiple of 0x4000 |

All messages of a cycle are only a header:

1. After the start, the client's I/O thread sends one message to say that it is ready.
2. For each cycle, the service fills in the input buffers, the frames and the time stamps, and sends a message to the
   port of the I/O thread. Its ID does not matter.
3. The client calls its I/O procedures on the shared buffers and sends a message back. The output can be played then.

The client can also skip a cycle; it then logs "skipping cycle due to overload". When exactly it does is not known.

## Not supported

- Changes of properties are not reported to listeners: the message for it is not known.
- A request to destroy a context was not observed. Contexts go away with their device or their client.
- `mlkf` and `prs#` of the system object, which the client asks for when it starts, are unknown properties here.

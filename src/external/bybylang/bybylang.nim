# bybylang.nim - standalone BybyLang to Nim AOT compiler.
# It intentionally has no GPU backend, kernel, or runtime dependency.
import strutils, os, osproc, tables, sequtils, times, hashes

type DiagSeverity = enum dsNote, dsWarning, dsError

var gDiagErrors = 0
var gDiagWarningsAsErrors = false

proc escapeLiteral(s: string): string =
  result = "\""
  for c in s:
    case c
    of '"': result.add "\\\""
    of '\\': result.add "\\\\"
    of '\n': result.add "\\n"
    else: result.add c
  result.add '"'

proc diagEmit(severity: DiagSeverity; file: string; line, col: int; msg: string;
              source = ""; caretLen = 1; notes: seq[string] = @[]) =
  var label = case severity
    of dsNote: "note"
    of dsWarning: "warning"
    of dsError: "error"
  if severity == dsWarning and gDiagWarningsAsErrors:
    label = "error"
    inc gDiagErrors
  elif severity == dsError:
    inc gDiagErrors
  else:
    discard
  let location = if file.len == 0: "" else: file &
    (if line > 0: ":" & $line else: "") &
    (if col > 0: ":" & $col else: "") & ": "
  stderr.writeLine(location & label & ": " & msg)
  if source.len > 0 and col > 0:
    stderr.writeLine(source)
    stderr.writeLine(repeat(' ', max(0, col - 1)) & "^" & repeat('~', max(0, caretLen - 1)))
  for note in notes: stderr.writeLine("note: " & note)
  stderr.flushFile()

# --------------------------
# Traceback system - LUÔN BẬT, IN RA TERMINAL
# --------------------------
type
  TraceLevel* = enum
    tlDebug, tlInfo, tlWarn, tlError

var gTraceEnabled = true
var gTraceLevel = tlWarn   # -v: info, -vv: debug

proc currentTime(): string =
  let t = getTime()
  return format(t, "HH:mm:ss")

proc trace*(level: TraceLevel, msg: string, file: string = "", line: int = 0)  =
  if not gTraceEnabled: return
  if level < gTraceLevel: return
  
  let prefix = case level
    of tlDebug: "[DEBUG]"
    of tlInfo: "[INFO]"
    of tlWarn: "[WARN]"
    of tlError: "[ERROR]"
  
  let loc = if file.len > 0: file else: "bybylang.nim"
  let ln = if line > 0: line else: instantiationInfo().line
  
  echo prefix & " " & currentTime() & " " & loc & ":" & $ln & " - " & msg

proc traceDebug*(msg: string)  = trace(tlDebug, msg)
proc traceInfo*(msg: string)  = trace(tlInfo, msg)
proc traceWarn*(msg: string)  = trace(tlWarn, msg)
proc traceError*(msg: string)  = trace(tlError, msg)

# --------------------------
# Helpers
# --------------------------
proc stripQuotes(s: string): string =
  if s.len >= 2 and s[0] == '"' and s[^1] == '"':
    return s[1..^2]
  else:
    return s
    
proc parseIntSafe(s: string): int =
  try:
    return parseInt(s)
  except:
    return 0

# --------------------------
# Types
# --------------------------
type
  Mode = enum
    Low, Mid, High

  Token = object
    sym: string
    text: string
    indent: int
    file: string   ## source file the line came from (as given on the command line / import)
    line: int      ## 1-based line number in `file`
    
# --------------------------
# Simulated RAM / bus / pins
# --------------------------
const RAM_SIZE = 1024
var RAM: array[0..RAM_SIZE-1, int]
var BUS: seq[string] = @[]
var Pins: array[0..31, bool]

var ignoreErrors = false
var quietMode = false

# function table holding body tokens
var funcTable = initTable[string, seq[Token]]()
proc tokenizeLine(line: string): Token =
  var tok: Token
  tok.indent = line.len - line.strip(chars={' ', '\t'}).len
  let clean = line.strip()

  if clean.len == 0:
    tok.sym = "empty"
    tok.text = ""
  elif clean.startsWith("#"):
    tok.sym = "comment"
    tok.text = clean
  elif clean.startsWith("function "):
    tok.sym = "function"
    tok.text = clean["function ".len..^1].strip()
  elif clean.startsWith("import nim "):
    # NEW: "import nim \"strutils\"" -> imports a REAL Nim module (not
    # a .bybylang file) - MUST be checked BEFORE the plain "import " branch,
    # otherwise that branch would take it for a .bybylang file name.
    tok.sym = "nimimport"
    tok.text = stripQuotes(clean["import nim ".len..^1].strip())
  elif clean.startsWith("import "):
    tok.sym = "import"
    tok.text = clean["import ".len..^1].strip()
  elif clean.startsWith("print "):
    tok.sym = "print"
    tok.text = clean
  else:
    tok.sym = "other"
    tok.text = clean

  return tok
# --------------------------
# Import system: "import filename" or "import \"path/name.bybylang\""
# Loaded recursively, import cycles prevented with `visited` (absolute paths).
# The import token is replaced by all tokens of the imported file (placed at
# the import position); it does not generate any Nim line itself.
# --------------------------
proc resolveImports(filename: string, visited: var seq[string]): seq[Token] =
  result = @[]
  let absPath = absolutePath(filename)
  if absPath in visited:
    traceDebug("Skipping already imported: " & filename)
    return
  visited.add(absPath)

  if not fileExists(filename):
    diagEmit(dsError, "", 0, 0, "file not found: " & filename)
    return

  traceInfo("Resolving imports for: " & filename)
  var lineNo = 0
  for line in lines(filename):
    inc lineNo
    var t = tokenizeLine(line)
    t.file = filename
    t.line = lineNo
    if t.sym == "import":
      var target = stripQuotes(t.text)
      if not target.endsWith(".bybylang"):
        target &= ".bybylang"
      if not fileExists(target):
        target = filename.parentDir() / target
      if not fileExists(target):
        diagEmit(dsError, filename, lineNo, t.indent + 1,
          "cannot find imported file '" & stripQuotes(t.text) & "'", line, line.strip().len)
        continue
      result.add(resolveImports(target, visited))
    else:
      result.add(t)
  traceDebug("Resolved " & $result.len & " tokens from " & filename)

# Reads the root .bybylang file + every imported file into one token list
proc tokenizeFile(filename: string): seq[Token] =
  traceInfo("Tokenizing file: " & filename)
  var visited: seq[string] = @[]
  result = resolveImports(filename, visited)
  traceInfo("Total tokens: " & $result.len)

# --------------------------
# Source mapping: every generated Nim line gets a trailing `#bb:<line>:<file>` comment, so an
# error reported by Nim can be translated back to the .bybylang line that produced it.
# --------------------------
var gSrcFiles: seq[string] = @[]

proc srcFileIndex(file: string): int =
  let at = gSrcFiles.find(file)
  if at >= 0: return at
  gSrcFiles.add file
  gSrcFiles.high

proc tagLines(lines: var seq[string]; from0: int; tok: Token) =
  if tok.line <= 0: return
  let marker = " #bb:" & $tok.line & ":" & $srcFileIndex(tok.file)
  for i in max(from0, 0) ..< lines.len:
    let l = lines[i]
    if l.len == 0 or '\n' in l or " #bb:" in l or l.strip().startsWith("#"): continue
    lines[i] = l & marker

# --------------------------
# Line classification shared by the code generator.
# --------------------------
proc isTrivia(t: Token): bool =
  ## Blank lines and comments never open or close a block.
  t.sym == "empty" or t.sym == "comment"

proc nextCode(tokens: seq[Token], idx: int): int =
  ## Index of the first token at or after idx that is not trivia.
  result = idx
  while result < tokens.len and tokens[result].isTrivia: inc result

proc isNimIdent(s: string): bool =
  if s.len == 0 or s[0] notin IdentStartChars: return false
  for c in s:
    if c notin IdentChars: return false
  true

proc functionName(header: string): string =
  ## "name(a: int): T {.p.}" -> "name"
  result = header.strip()
  for i, c in result:
    if c notin IdentChars: return result[0 ..< i]

proc functionSignature(header: string): string =
  ## "name" -> "name()"; a header with a parameter list stays as written.
  let h = header.strip()
  let name = functionName(h)
  let rest = h[name.len..^1].strip()
  if rest.startsWith("("): h
  elif rest.len > 0: name & "() " & rest
  else: name & "()"

proc functionParams(header: string): seq[string] =
  ## Parameter names of "name(a, b: int; c = 1)".
  let open = header.find('(')
  let close = header.find(')')
  if open < 0 or close < open: return
  for group in header[open + 1 ..< close].split({',', ';'}):
    var name = group
    let cut = name.find({':', '='})
    if cut >= 0: name = name[0 ..< cut]
    name = name.strip()
    if name.isNimIdent: result.add name

proc declaredNames(line: string): seq[string] =
  ## Names introduced by "var a, b: T", "let x {.global.} = y", "const K = 1".
  var rest = line.split(maxsplit = 1)[^1]
  let cut = rest.find({'=', ':'})
  if cut >= 0: rest = rest[0 ..< cut]
  for part in rest.split(','):
    var name = part
    let pragma = name.find("{.")
    if pragma >= 0: name = name[0 ..< pragma]
    name = name.strip().strip(chars = {'*'})
    if name.isNimIdent: result.add name

proc isDeclaration(line: string): bool =
  line.startsWith("var ") or line.startsWith("let ") or line.startsWith("const ")

proc assignTarget(line: string): string =
  ## "name = expr" -> "name". Field/index targets ("a.b = x", "a[i] = x"),
  ## compound operators ("x += 1") and comparisons return "" and are emitted
  ## unchanged as Nim.
  let eq = line.find('=')
  if eq <= 0 or (eq + 1 < line.len and line[eq + 1] == '='): return ""
  if line[eq - 1] in {'!', '<', '>', '=', '+', '-', '*', '/', '&', '%', '|',
                      '^', '~', '.', '@', '$', ':'}:
    return ""
  let left = line[0 ..< eq].strip()
  if left.isNimIdent: left else: ""

proc diagStatement(line: string): string =
  ## "warn", "error" or "traceback" when `line` is that statement ("" otherwise).
  ## `error = 3` or `warn.x` are ordinary Nim and stay untouched.
  for word in ["warn", "error", "traceback"]:
    if line == word:
      return (if word == "traceback": word else: "")
    if line.startsWith(word & " "):
      let rest = line[word.len..^1].strip()
      if rest.len > 0 and (rest[0] in {'"', '$', '_'} or rest[0].isAlphaAscii):
        return word
  ""

proc isTypeSection(line: string): bool =
  line == "type" or line.startsWith("type ")

proc isBlockHeader(line: string): bool =
  ## Nim statements that own an indented block, besides if/elif/else/while/for.
  if not line.endsWith(":"): return false
  let word = line.split({' ', ':'})[0]
  word in ["try", "except", "finally", "of", "when", "block", "case", "defer"]

# --------------------------
# Hardware-level functions
# --------------------------
proc apuTran(name: string, payload: string) =
  traceDebug("apuTran: " & name & " -> " & payload)
  BUS.add(payload)
  if not quietMode:
    echo "[APU-TRAN] ", name, " -> ", payload

proc apuMem(action: string, target: string, value: string) =
  traceDebug("apuMem: " & action & " " & target & " " & value)
  let ramAddr = parseIntSafe(target.replace("RAM",""))
  if ramAddr < 0 or ramAddr >= RAM_SIZE:
    traceError("Invalid RAM address: " & $ramAddr)
    if not ignoreErrors:
      echo "[ERROR] Invalid RAM address: ", ramAddr
      quit(1)
    return
  if action == "write":
    RAM[ramAddr] = parseIntSafe(value)
    if not quietMode:
      echo "[APU-MEM] RAM[", ramAddr, "] <- ", value
  elif action == "read":
    if not quietMode:
      echo "[APU-MEM] RAM[", ramAddr, "] -> ", RAM[ramAddr]

proc apuCore(mode: int, code: string) =
  traceDebug("apuCore: mode=" & $mode & " code=" & code)
  if not quietMode:
    echo "[APU-CORE] Mode: ", mode, ", running: ", code

proc apuPin(pin: int, state: string) =
  traceDebug("apuPin: pin=" & $pin & " state=" & state)
  if pin < 0 or pin > 31:
    traceError("Invalid pin: " & $pin)
    if not ignoreErrors:
      echo "[ERROR] Invalid pin: ", pin
      quit(1)
    return
  Pins[pin] = (state == "high")
  if not quietMode:
    echo "[APU-PIN] pin ", pin, " set ", state

proc bitSend(bits: string) =
  traceDebug("bitSend: " & bits)
  BUS.add(bits)
  if not quietMode:
    echo "[BIT-SEND] ", bits

proc bitRecv() =
  traceDebug("bitRecv")
  if BUS.len > 0:
    let b = BUS[0]
    delete(BUS, 0)
    if not quietMode:
      echo "[BIT-RECV] ", b
  else:
    if not quietMode:
      echo "[BIT-RECV] empty"

proc memMap(target: string) =
  traceDebug("memMap: " & target)
  if not quietMode:
    echo "[MEM-MAP] ", target

proc memPush(target: string, value: string) =
  traceDebug("memPush: " & target & " <- " & value)
  if not quietMode:
    echo "[MEM-PUSH] ", target, " <- ", value

proc tranPulse(pin: int, width: string) =
  traceDebug("tranPulse: pin=" & $pin & " width=" & width)
  if not quietMode:
    echo "[TRAN-PULSE] pin ", pin, " width ", width

# --------------------------
# Generate Nim code + compile to binary release
# --------------------------
# --------------------------
# Recursive code generation for a block of statements
# --------------------------
# Nests to ANY DEPTH: if in if, while in if, for in while.
# Each statement that opens a new block
# (if/elif/else/while/for) calls this function again (recursively) for its body,
# instead of duplicating the handling code per level like the old version.
proc genBlock(tokens: seq[Token], idx: var int, indent: string,
              funcNames: seq[string], localVars: var seq[string]): seq[string]

proc genRawBlock(tokens: seq[Token], idx: var int, indent: string,
                 blockIndent: int): seq[string] =
  ## A type section is plain Nim: emit its header and every deeper line
  ## unchanged, keeping their indentation relative to the first body line.
  result = @[indent & tokens[idx].text]
  idx.inc
  var bodyIndent = -1
  while idx < tokens.len:
    let j = nextCode(tokens, idx)
    if j >= tokens.len or tokens[j].indent <= blockIndent: break
    if bodyIndent < 0: bodyIndent = tokens[j].indent
    let t = tokens[j]
    result.add(indent & "  " & " ".repeat(max(0, t.indent - bodyIndent)) & t.text)
    idx = j + 1

# Shared by if/elif/else/while/for: emits the header line, then either recurses into
# the body (when the next line is indented deeper) or emits "discard" (empty block).
proc genHeaderedBlock(tokens: seq[Token], idx: var int, indent: string, headerLine: string,
                       blockIndent: int, funcNames: seq[string], localVars: var seq[string]): seq[string] =
  result = @[indent & headerLine]
  idx.inc
  let body = nextCode(tokens, idx)
  if body < tokens.len and tokens[body].indent > blockIndent:
    result.add(genBlock(tokens, idx, indent & "  ", funcNames, localVars))
  else:
    result.add(indent & "  discard")

proc rawNimDeclaration(tokens: seq[Token]): seq[string] =
  ## Preserve top-level Nim FFI declarations and their optional bodies.
  if tokens.len == 0: return
  result.add(tokens[0].text)
  var bodyIndent = -1
  for i in 1 ..< tokens.len:
    let token = tokens[i]
    if token.sym == "empty":
      result.add("")
      continue
    if bodyIndent < 0: bodyIndent = token.indent
    result.add("  " & " ".repeat(max(0, token.indent - bodyIndent)) & token.text)

proc genBlock(tokens: seq[Token], idx: var int, indent: string,
              funcNames: seq[string], localVars: var seq[string]): seq[string] =
  result = @[]
  let first = nextCode(tokens, idx)
  if first >= tokens.len:
    idx = first
    return

  let blockIndent = tokens[first].indent
  var tagMark = 0
  var tagTok: Token

  while idx < tokens.len and (tokens[idx].isTrivia or tokens[idx].indent >= blockIndent):
    let tk = tokens[idx]
    # Lines produced by the previous token belong to that token.
    tagLines(result, tagMark, tagTok)
    tagMark = result.len
    tagTok = tk

    if tk.indent > blockIndent:
      idx.inc
      continue

    case tk.sym
    of "empty":
      idx.inc

    of "comment":
      idx.inc

    of "import":
      idx.inc

    of "nimimport":
      # ALREADY collected and emitted once at the top of the file in generateNimCode -
      # skipped here to avoid emitting it twice or in the wrong place (Nim
      # does NOT allow "import" inside a proc body, only at the top-level
      # module scope).
      idx.inc

    of "print":
      traceDebug("Generating print: " & tk.text)
      result.add(indent & "echo " & tk.text["print".len..^1].strip())
      idx.inc

    of "function":
      # Top-level functions are emitted by generateNimCode; a nested one is
      # emitted here as a local proc.
      let header = tk.text
      var fnVars = functionParams(header) & @["result"]
      result.add(indent & "proc " & functionSignature(header) & " =")
      idx.inc
      let body = nextCode(tokens, idx)
      if body < tokens.len and tokens[body].indent > tk.indent:
        result.add(genBlock(tokens, idx, indent & "  ", funcNames, fnVars))
      else:
        result.add(indent & "  discard")

    else:
      let line = tk.text.strip()

      if line.len == 0:
        idx.inc

      elif line.startsWith("#"):
        idx.inc

      elif line.startsWith("if ") or line.startsWith("elif ") or line == "else:":
        traceDebug("Generating conditional: " & line)
        result.add(genHeaderedBlock(tokens, idx, indent, line, blockIndent, funcNames, localVars))

      elif line.startsWith("while "):
        traceDebug("Generating while: " & line)
        result.add(genHeaderedBlock(tokens, idx, indent, line, blockIndent, funcNames, localVars))

      elif line.startsWith("for "):
        var forLine = line
        if "range(" in forLine:
          let inside = forLine.split("range(")[1].split(")")[0]
          let parts = inside.split(",")
          if parts.len == 2:
            forLine = forLine.replace("range(" & inside & ")",
                                       parts[0].strip() & ".." & parts[1].strip())
        traceDebug("Generating for: " & forLine)
        result.add(genHeaderedBlock(tokens, idx, indent, forLine, blockIndent, funcNames, localVars))

      elif line.startsWith("call "):
        let parts = line.split()
        if parts.len >= 2:
          let fname = parts[1]
          if fname in funcNames:
            result.add(indent & fname & "()")
          else:
            traceWarn("Function not found: " & fname)
            result.add(indent & "# [WARN] function not found: " & fname)
        idx.inc

      elif line in funcNames:
        result.add(indent & line & "()")
        idx.inc

      elif line.startsWith("mode is"):
        let parts = line.split()
        if parts.len >= 3:
          let m = parseIntSafe(parts[2])
          case m
          of 1: result.add(indent & "echo \"Mode 1: Low-level\"")
          of 2: result.add(indent & "echo \"Mode 2: Mid-level\"")
          of 3: result.add(indent & "echo \"Mode 3: High-level\"")
          of 4: result.add(indent & "echo \"Mode 4: Web-level\"")
          else: result.add(indent & "echo \"Unknown mode: " & $m & "\"")
        idx.inc

      elif line.startsWith("apu tran"):
        let parts = line.split("with")
        let name = stripQuotes(parts[0].split()[2].strip())
        let payload = parts[1].strip()
        result.add(indent & "apuTran(\"" & name & "\", " & payload & ")")
        idx.inc

      elif line.startsWith("apu mem"):
        let parts = line.split("with")
        let left = parts[0].split()
        let action = left[2]
        let target = stripQuotes(left[3])
        let value = parts[1].strip()
        result.add(indent & "apuMem(\"" & action & "\", \"" & target & "\", \"" & value & "\")")
        idx.inc

      elif line.startsWith("apu core"):
        result.add(indent & "apuCore(1, \"run\")")
        idx.inc

      elif line.startsWith("apu pin"):
        let words = line.split()
        result.add(indent & "apuPin(" & words[2] & ", \"" & words[4] & "\")")
        idx.inc

      elif line.startsWith("bit send"):
        result.add(indent & "bitSend(\"" & line.split()[2] & "\")")
        idx.inc

      elif line.startsWith("bit recv"):
        result.add(indent & "bitRecv()")
        idx.inc

      elif line.startsWith("mem map"):
        result.add(indent & "memMap(\"" & stripQuotes(line.split()[2]) & "\")")
        idx.inc

      elif line.startsWith("mem push"):
        let parts = line.split("with")
        result.add(indent & "memPush(\"" & stripQuotes(parts[0].split()[2]) & "\", \"" & parts[1].strip() & "\")")
        idx.inc

      elif line.startsWith("tran pulse"):
        let words = line.split()
        result.add(indent & "tranPulse(" & words[3] & ", \"" & words[^1] & "\")")
        idx.inc

      elif diagStatement(line) != "":
        # warn "text" / error "text" / traceback ["note"]: pass the .bybylang position along.
        let word = diagStatement(line)
        let rest = line[word.len..^1].strip()
        let where = ", " & escapeLiteral(tk.file) & ", " & $tk.line & ")"
        case word
        of "warn": result.add(indent & "diagWarn(" & rest & where)
        of "error": result.add(indent & "diagError(" & rest & where)
        else: result.add(indent & "diagTraceback(" & (if rest.len > 0: rest else: "\"\"") & where)
        idx.inc

      elif isTypeSection(line):
        result.add(genRawBlock(tokens, idx, indent, blockIndent))

      elif isBlockHeader(line):
        result.add(genHeaderedBlock(tokens, idx, indent, line, blockIndent, funcNames, localVars))

      elif isDeclaration(line):
        for name in declaredNames(line):
          if name notin localVars: localVars.add(name)
        result.add(indent & line)
        idx.inc

      elif assignTarget(line).len > 0:
        # First plain "name = expr" declares the variable.
        let left = assignTarget(line)
        let right = line[line.find('=') + 1..^1].strip()
        if left notin localVars:
          localVars.add(left)
          result.add(indent & "var " & left & " = " & right)
        else:
          result.add(indent & left & " = " & right)
        idx.inc

      else:
        result.add(indent & line)
        idx.inc
  tagLines(result, tagMark, tagTok)
# --------------------------
# Translate Nim's diagnostics on the generated file back to .bybylang positions
# --------------------------
var rawNimOutput = false        ## --raw-nim: also print Nim's own output
var showNimWarnings = false     ## --nim-warnings: report Nim warnings of the generated code
var strictMode = false          ## --strict: Nim's strictDefs/strictCaseObjects checks as errors
var emitNimFile = ""            ## --emit-nim=FILE: also save the generated Nim code (debugging)
var omitBybyLangRuntime = false ## --no-bybylang-runtime: omit the optional BybyLang runtime import from generated modules

type NimDiag = object
  path, sev, msg: string
  line, col: int
  notes: seq[string]

proc parseNimOutput(output: string): seq[NimDiag] =
  for raw in output.splitLines:
    let ln = raw.strip(trailing = true)
    var matched = false
    let lp = ln.find('(')
    let rp = if lp > 0: ln.find(')', lp) else: -1
    if lp > 0 and rp > lp and rp + 2 < ln.len and ln[rp + 1] == ' ':
      let inside = ln[lp + 1 ..< rp].split(", ")
      let colon = ln.find(':', rp + 2)
      if inside.len == 2 and colon > rp:
        try:
          result.add NimDiag(path: ln[0 ..< lp], line: parseInt(inside[0]), col: parseInt(inside[1]),
                             sev: ln[rp + 2 ..< colon], msg: ln[colon + 1 .. ^1].strip())
          matched = true
        except ValueError: discard
    if not matched and result.len > 0 and ln.strip().len > 0 and
        not ln.startsWith("Hint:") and not ln.allCharsInSet({'.', ' '}):
      result[^1].notes.add ln.strip()

var gSrcCache = initTable[string, seq[string]]()

proc sourceLines(file: string): seq[string] =
  if file notin gSrcCache:
    gSrcCache[file] = if fileExists(file): readFile(file).splitLines else: @[]
  gSrcCache[file]

proc markerOf(nimLine: string): tuple[line, file: int] =
  ## Parse the trailing `#bb:<line>:<file>` marker; (0, -1) when there is none.
  let at = nimLine.rfind(" #bb:")
  if at < 0: return (0, -1)
  let parts = nimLine[at + 5 .. ^1].split(':')
  try: (parseInt(parts[0]), parseInt(parts[1])) except ValueError: (0, -1)

proc stripMarker(nimLine: string): string =
  let at = nimLine.rfind(" #bb:")
  if at < 0: nimLine else: nimLine[0 ..< at]

proc reportNimOutput(output: string, nimLines: seq[string]): int =
  ## Print the diagnostics that belong to the generated code as clang-style messages on the
  ## .bybylang source. The code is compiled from stdin, so Nim names it `stdinfile.nim`.
  ## Returns the number of errors shown.
  for d in parseNimOutput(output):
    let ours = d.path.extractFilename == "stdinfile.nim"
    let isError = d.sev == "Error"
    if not isError and not (ours and showNimWarnings and d.sev == "Warning"): continue
    if not ours:
      # an error inside a library module: no .bybylang position exists
      diagEmit(dsError, d.path, d.line, d.col, d.msg, notes = d.notes)
      inc result
      continue
    var at = d.line
    var mk = if at >= 1 and at <= nimLines.len: markerOf(nimLines[at - 1]) else: (0, -1)
    var useEnd = false
    # "expected ')'" and indentation errors are found at the token AFTER the mistake: blame the
    # end of the previous statement, like a C compiler does.
    if at >= 1 and at <= nimLines.len and
        (d.msg.startsWith("expected") or d.msg.startsWith("invalid indentation")):
      let gen = stripMarker(nimLines[at - 1])
      let genIndent = gen.len - gen.strip(trailing = false).len
      var got = ""
      let gotAt = d.msg.find("but got: '")
      if gotAt >= 0: got = d.msg[gotAt + 10 .. ^1].strip(chars = {'\''})
      if (got.len > 0 and gen.strip().startsWith(got)) or d.col <= genIndent + 1:
        var j = at - 1
        while j >= 1 and markerOf(nimLines[j - 1]).file < 0: dec j
        if j >= 1:
          mk = markerOf(nimLines[j - 1])
          useEnd = true
    if mk.file < 0:
      var j = at
      while j >= 1 and markerOf(nimLines[j - 1]).file < 0: dec j
      if j >= 1: mk = markerOf(nimLines[j - 1])
    if mk.file < 0 or mk.file >= gSrcFiles.len:
      diagEmit(dsError, "(generated)", d.line, d.col, d.msg, notes = d.notes)
      inc result
      continue
    let file = gSrcFiles[mk.file]
    let src = sourceLines(file)
    let srcText = if mk.line >= 1 and mk.line <= src.len: src[mk.line - 1] else: ""
    let srcIndent = srcText.len - srcText.strip(trailing = false).len
    var col = srcIndent + 1
    var width = max(1, srcText.strip().len)
    if useEnd:
      col = srcText.strip(leading = false).len + 1
      width = 1
    elif at >= 1 and at <= nimLines.len:
      let gen = stripMarker(nimLines[at - 1])
      let genIndent = gen.len - gen.strip(trailing = false).len
      if gen.strip() == srcText.strip():
        col = min(max(srcIndent + (d.col - genIndent), srcIndent + 1), srcText.len)
        width = 1
    diagEmit(dsError, file, mk.line, col, d.msg, srcText, width, d.notes)
    inc result

# --------------------------
# Generate Nim code + compile to binary release
# --------------------------
type AotOutput = enum
  aotExecutable, aotSharedLibrary, aotObject

proc generateNimCode(tokens: seq[Token], outFile: string, output: AotOutput) =
  traceInfo("Generating Nim code for: " & outFile)
  # Split the program into top-level type/const declarations, functions (in
  # source order, so a function may call any function defined above it) and
  # the remaining top-level statements. Declarations come first in the
  # output so functions can use the types.
  var funcHeaders = initOrderedTable[string, string]()
  var funcBodiesLocal = initOrderedTable[string, seq[Token]]()
  var funcTokens = initTable[string, Token]()
  var declTokens: seq[Token] = @[]
  var rawNimDecls: seq[seq[Token]] = @[]
  var mainTokens: seq[Token] = @[]
  var idx = 0

  proc takeBlock(tokens: seq[Token], idx: var int, baseIndent: int): seq[Token] =
    while idx < tokens.len:
      let j = nextCode(tokens, idx)
      if j >= tokens.len or tokens[j].indent <= baseIndent: break
      while idx <= j:
        result.add(tokens[idx])
        idx.inc

  while idx < tokens.len:
    let t = tokens[idx]
    if t.sym == "function" and t.indent == 0:
      let fname = functionName(t.text)
      idx.inc
      let body = takeBlock(tokens, idx, t.indent)
      if fname in funcBodiesLocal:
        traceWarn("Function redefined: " & fname)
      funcHeaders[fname] = t.text
      funcTokens[fname] = t
      funcBodiesLocal[fname] = body
      traceDebug("Found function: " & fname & " with " & $body.len & " body tokens")
    elif t.indent == 0 and t.sym == "other" and
        (t.text.isTypeSection or t.text.startsWith("const ")):
      declTokens.add(t)
      idx.inc
      declTokens.add(takeBlock(tokens, idx, t.indent))
    elif t.indent == 0 and t.sym == "other" and t.text.startsWith("proc "):
      let header = t
      idx.inc
      var rawDecl = @[header]
      rawDecl.add(takeBlock(tokens, idx, t.indent))
      rawNimDecls.add(rawDecl)
    else:
      mainTokens.add(t)
      idx.inc

  # --- the generated module lives only in memory ---
  var code = newSeq[string]()
  if output == aotObject:
    code.add("when not (defined(gcc) or defined(clang)):")
    code.add("  {.error: \"--obj requires GCC or Clang\".}")
  if strictMode:
    # Nim's own definite-initialization and case-object field checks, as errors (module local:
    # library modules are not affected).
    code.add("{.experimental: \"strictDefs\".}")
    code.add("{.experimental: \"strictCaseObjects\".}")
    code.add("{.warningAsError[ProveInit]: on.}")
    code.add("{.warningAsError[Uninit]: on.}")
    code.add("{.warningAsError[ProveField]: on.}")
  code.add("import strutils")
  if not omitBybyLangRuntime:
    code.add("import bybylang")
  code.add("proc diagWarn(msg: string, file = \"\", line = 0) = stderr.writeLine(file, \"\", if line > 0: \"(\" & $line & \") \" else: \"\", \"warning: \", msg)")
  code.add("proc diagError(msg: string, file = \"\", line = 0) =")
  code.add("  stderr.writeLine(file, \"\", if line > 0: \"(\" & $line & \") \" else: \"\", \"error: \", msg)")
  code.add("  raise newException(ValueError, msg)")
  code.add("proc diagTraceback(msg = \"\", file = \"\", line = 0) = stderr.writeLine(\"traceback: \", msg, \" \", file, \" \", line)")
  # NEW: collects ALL "import nim \"X\"" from every token (including files
  # imported through resolveImports - the nimimport tokens survive
  # resolution) - emitted ONCE at the top
  # of the file, no duplicates, BEFORE any proc/top-level code (Nim requires
  # imports at module scope, the earlier the safer).
  var nimImportsSeen = initTable[string, bool]()
  for t in tokens:
    if t.sym == "nimimport" and t.text.len > 0 and t.text notin nimImportsSeen:
      nimImportsSeen[t.text] = true
      code.add("import " & t.text)
  code.add("const RAM_SIZE = 1024")
  code.add("var RAM: array[0..RAM_SIZE-1, int]")
  code.add("var BUS: seq[string] = @[]")
  code.add("var Pins: array[0..31, bool]")
  code.add("")
  code.add("proc stripQuotes(s: string): string =")
  code.add("  if s.len >= 2 and s[0] == '\"' and s[^1] == '\"':")
  code.add("    return s[1..^2]")
  code.add("  else:")
  code.add("    return s")
  code.add("")
  # --- proc HW ---
  code.add("proc apuTran(name: string, payload: string) =")
  code.add("  BUS.add(payload)")
  code.add("  echo \"[APU-TRAN] \", name, \" -> \", payload")
  code.add("")
  code.add("proc apuMem(action: string, target: string, value: string) =")
  code.add("  var ramAddr = parseInt(target.replace(\"RAM\", \"\"))")
  code.add("  if action == \"write\":")
  code.add("    RAM[ramAddr] = parseInt(value)")
  code.add("  elif action == \"read\":")
  code.add("    echo \"[APU-MEM] RAM[\", ramAddr, \"] -> \", RAM[ramAddr]")
  code.add("")
  code.add("proc apuCore(mode: int, code: string) =")
  code.add("  echo \"[APU-CORE] Mode:\", mode, \" run:\", code")
  code.add("")
  code.add("proc apuPin(pin: int, state: string) =")
  code.add("  Pins[pin] = (state == \"high\")")
  code.add("")
  code.add("proc bitSend(bits: string) =")
  code.add("  BUS.add(bits)")
  code.add("")
  code.add("proc bitRecv() =")
  code.add("  if BUS.len > 0:")
  code.add("    echo BUS[0]")
  code.add("    delete(BUS, 0)")
  code.add("  else:")
  code.add("    echo \"[BIT-RECV] empty\"")
  code.add("")
  code.add("proc memMap(target: string) =")
  code.add("  echo \"[MEM-MAP] \", target")
  code.add("")
  code.add("proc memPush(target: string, value: string) =")
  code.add("  echo \"[MEM-PUSH] \", target, \" <- \", value")
  code.add("")
  code.add("proc tranPulse(pin: int, width: string) =")
  code.add("  echo \"[TRAN-PULSE] pin \", pin, \" width \", width")
  code.add("")

  # --- collect the function names ---
  var funcNames: seq[string] = @[]
  for k, _ in funcBodiesLocal:
    funcNames.add(k)

  # --- 1. Top-level type/const declarations ---
  if declTokens.len > 0:
    var declVars: seq[string] = @[]
    var didx = 0
    code.add("")
    for l in genBlock(declTokens, didx, "", funcNames, declVars): code.add(l)

  for rawDecl in rawNimDecls:
    code.add("")
    for line in rawNimDeclaration(rawDecl): code.add(line)

  # --- 2. Functions, in source order ---
  traceInfo("Generating " & $funcBodiesLocal.len & " functions")
  for k, v in funcBodiesLocal:
    code.add("")
    var header = @["proc " & functionSignature(funcHeaders[k]) & " ="]
    tagLines(header, 0, funcTokens[k])
    code.add(header[0])
    var localVars = functionParams(funcHeaders[k]) & @["result"]
    var bidx = 0
    let bodyLines = genBlock(v, bidx, "  ", funcNames, localVars)
    if bodyLines.len == 0:
      code.add("  discard")
    else:
      for l in bodyLines: code.add(l)

  # --- 3. Top-level statements ---
  code.add("")
  var topVars: seq[string] = @[]
  var tidx = 0
  if mainTokens.len > 0:
    traceInfo("Generating top-level code")
    let topLines = genBlock(mainTokens, tidx, "", funcNames, topVars)
    for l in topLines: code.add(l)

  let source = code.join("\n") & "\n"
  traceInfo("Generated " & $code.len & " lines of Nim code (in memory)")
  if emitNimFile.len > 0:
    # debugging aid only: the build itself never reads this file
    writeFile(emitNimFile, source)
    traceInfo("Wrote the generated Nim code to: " & emitNimFile)

  # The code goes to `nim c -` through a pipe. Nim runs in the directory of the output, where the
  # .nim file used to be written, so nim.cfg lookup, relative `--path` options and relative
  # `import nim` paths resolve exactly as before.
  let outAbs = absolutePath(outFile)
  let workDir = outAbs.parentDir()
  createDir(workDir)
  # Every program compiled from stdin is the module `stdinfile`: give each output its own
  # nimcache so two builds never share (or race on) the same C files.
  let tag = outAbs.extractFilename & "_" & toHex(cast[uint32](hash(outAbs)))
  var nimcacheDir = getEnv("BYBYLANG_NIMCACHE").strip()
  if nimcacheDir.len > 0:
    nimcacheDir = nimcacheDir / tag
  else:
    when defined(linux):
      # a RAM disk when there is one
      if dirExists("/dev/shm"):
        nimcacheDir = "/dev/shm" / ("bybylang-" & getEnv("USER", "user")) / tag
    if nimcacheDir.len == 0:
      nimcacheDir = getCacheDir() / "bybylang" / tag
  let nimcacheArg = " --nimcache:" & quoteShell(absolutePath(nimcacheDir))
  # `traceback` needs Nim stack frames, which -d:release drops; turn them on only when it is used.
  var usesTraceback = false
  for t in tokens:
    if t.sym == "other" and (t.text == "traceback" or t.text.startsWith("traceback ")):
      usesTraceback = true
  let stackFlags = if usesTraceback: " --stackTrace:on --lineTrace:on" else: ""
  # BYBYLANG_NIM_FLAGS adds Nim options (for example a cross-compile: --cpu:arm64 --passC:"-arch arm64").
  let extraFlags = getEnv("BYBYLANG_NIM_FLAGS").strip()
  let targetFlags = case output
    of aotExecutable: ""
    of aotSharedLibrary: " --app:lib"
    of aotObject:
      # Partially link just the compiled objects. The final linker supplies libraries and startup code.
      # Use only target link flags here; Nim's normal object link options may include host-only libraries such as -ldl.
      const linkTemplate = "-r -nostdlib -o $exefile $objfiles"
      let objectLinkFlags = getEnv("BYBYLANG_NIM_LINK_FLAGS").strip()
      var flags = " --backend:c --app:console --noMain:on --passC:-fPIC"
      for compiler in ["gcc", "clang"]:
        flags.add " --" & compiler & ".linkTmpl:" &
          quoteShell(objectLinkFlags & " " & linkTemplate)
        # The Darwin driver otherwise uses the host architecture for the partial link.
        for (cpu, arch) in [("i386", "i386"), ("amd64", "x86_64"), ("arm64", "arm64")]:
          flags.add " --" & cpu & ".macosx." & compiler & ".linkTmpl:" &
            quoteShell("-arch " & arch & " " & objectLinkFlags & " " & linkTemplate)
      flags
  let cmd = "nim c -d:release --hints:off --colors:off" & stackFlags &
    (if extraFlags.len > 0: " " & extraFlags else: "") & targetFlags &
    " --path:" & quoteShell(getAppDir()) & nimcacheArg & " -o:" & quoteShell(outAbs) & " -"
  traceInfo("Compiling from memory with: " & cmd)
  let res = execCmdEx(cmd, input = source, workingDir = workDir)
  if rawNimOutput: echo res.output
  let shown = reportNimOutput(res.output, source.splitLines)
  if res.exitCode != 0:
    if shown == 0 and not rawNimOutput:
      # Nim failed without a diagnostic we can place: show what it said.
      diagEmit(dsError, "", 0, 0, "Nim failed to build the generated code (exit " &
        $res.exitCode & ")", notes = @[res.output.strip()])
    stderr.writeLine $max(shown, 1) & " error(s) generated."
    quit(1)
  let outputKind = case output
    of aotExecutable: "executable"
    of aotSharedLibrary: "shared library"
    of aotObject: "object file"
  traceInfo("Built " & outputKind & ": " & outFile)

# --------------------------
# Main
# --------------------------
proc main() =
  var inputFile = ""
  var args = commandLineParams()
  var aotFile = ""
  var libFile = ""
  var objFile = ""
  
  for i, a in args:
    if a == "--ignore-errors":
      ignoreErrors = true
    elif a == "--quiet":
      quietMode = true
    elif a == "-v" or a == "--verbose":
      gTraceLevel = tlInfo
    elif a == "-vv":
      gTraceLevel = tlDebug
    elif a == "--raw-nim":
      rawNimOutput = true
    elif a == "--nim-warnings":
      showNimWarnings = true
    elif a == "-Werror":
      gDiagWarningsAsErrors = true
    elif a == "--strict":
      strictMode = true
    elif a.startsWith("--emit-nim="):
      emitNimFile = a["--emit-nim=".len .. ^1]
    elif a == "--no-bybylang-runtime":
      omitBybyLangRuntime = true
    elif a.startsWith("--aot="):
      aotFile = a["--aot=".len .. ^1]
    elif a == "--lib" or a.startsWith("--lib="):
      if a.len <= "--lib=".len:
        diagEmit(dsError, "", 0, 0, "specify the shared library path with --lib=FILE")
        quit(1)
      libFile = a["--lib=".len .. ^1]
    elif a == "--obj" or a.startsWith("--obj="):
      if a.len <= "--obj=".len:
        diagEmit(dsError, "", 0, 0, "specify the object file path with --obj=FILE")
        quit(1)
      objFile = a["--obj=".len .. ^1]
    elif a == "--help" or a == "-h":
      echo "Usage: bybylang <file.bybylang> [options]"
      echo ""
      echo "Options:"
      echo "  --aot=FILE          Compile to executable FILE"
      echo "  --lib=FILE          Compile to a shared library, adding the platform extension if omitted"
      echo "  --obj=FILE          Compile to a relocatable object, adding .o if omitted"
      echo "  --ignore-errors     Ignore non-fatal errors"
      echo "  --quiet             Suppress informational output"
      echo "  -v, -vv             Verbose compiler log (info / debug)"
      echo "  --raw-nim           Also print the Nim compiler's own output"
      echo "  --nim-warnings      Report Nim warnings of the generated code"
      echo "  -Werror             Treat warnings as errors"
      echo "  --strict            Nim definite-initialization and case-object field checks as errors"
      echo "  --emit-nim=FILE     Also save the generated Nim code to FILE (the build uses memory)"
      echo "  --no-bybylang-runtime  Omit the optional BybyLang runtime import for C ABI modules"
      echo "  --help, -h          Show this help"
      quit(0)
    elif i == 0 or inputFile == "":
      inputFile = a

  if inputFile == "":
    echo "Usage: bybylang <file.bybylang> [--aot=FILE | --lib=FILE | --obj=FILE] [options]"
    quit(1)

  if [aotFile, libFile, objFile].countIt(it.len > 0) > 1:
    diagEmit(dsError, "", 0, 0, "specify one of --aot=FILE, --lib=FILE, or --obj=FILE")
    quit(1)

  if not fileExists(inputFile):
    echo "[ERROR] File not found: ", inputFile
    quit(1)

  traceInfo("Starting BybyLang with file: " & inputFile)
  traceDebug("Arguments: " & $args)

  let tokens = tokenizeFile(inputFile)
  if gDiagErrors > 0 and not ignoreErrors:
    stderr.writeLine $gDiagErrors & " error(s) generated."
    quit(1)
  traceInfo("Tokenization complete, " & $tokens.len & " tokens")

  if objFile.len > 0:
    generateNimCode(tokens, objFile.addFileExt("o"), aotObject)
  elif libFile.len > 0:
    generateNimCode(tokens, libFile.addFileExt(DynlibFormat.splitFile.ext), aotSharedLibrary)
  elif aotFile != "":
    traceInfo("Generating AOT executable: " & aotFile)
    generateNimCode(tokens, aotFile, aotExecutable)
  else:
    traceInfo("No AOT output specified")

  traceInfo("BybyLang finished")

when isMainModule:
  try:
    main()
  except CatchableError as e:
    # A compiler failure is reported as a diagnostic; the Nim stack trace only with -v.
    diagEmit(dsError, "", 0, 0, e.msg)
    if gTraceLevel <= tlInfo: stderr.writeLine e.getStackTrace()
    quit(1)

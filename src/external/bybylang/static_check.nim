## static_check.nim - compile-time detection of operations that always fail at run time.
##
## Nim checks indices, divisions, conversions and arithmetic while the program runs; a wrong
## constant only shows up as a crash (`IndexDefect`, `DivByZeroDefect`, `RangeDefect`,
## `OverflowDefect`, a nil dereference, `UnpackDefect`) when that line executes. Like rustc's
## `unconditional_panic` and `arithmetic_overflow` lints, this pass evaluates what is known
## before generating code and rejects a statement that can never succeed:
##
##   let a = [1, 2, 3]
##   let i = 5
##   echo a[i]          # error: this operation will panic at runtime
##                      # note: index out of bounds: the length is 3 but the index is 5
##
## Facts are only taken from values that cannot change: `const`/`let` integers, the length of
## array literals and array types, of immutable seq/string literals, a `none` option bound with
## `let`, and a local `var` of a ref type that was never assigned. A statement or block whose
## condition mentions a tracked name (`if i < a.len:`, `p != nil and ...`), calls a function of
## the program, or may assign a value drops the fact, so a guarded access is never reported.
## Inside `try` the finding is a warning (the program may catch it).

import std/[strutils, tables, sets]
import ./diag as dg

type
  CheckLine* = object
    file*: string     ## source file of the line
    line*: int        ## 1-based line number
    indent*: int      ## indentation of the line
    text*: string     ## the stripped line
    source*: string   ## the full source line (for the caret)
    sym*: string      ## tokenizer kind: "function", "microkernel", "print", "other", ...

  TokKind = enum tkIdent, tkInt, tkFloat, tkStr, tkChar, tkOp, tkOpen, tkClose, tkComma, tkSemi
  Tok = object
    kind: TokKind
    text: string      ## identifier (normalized), operator or bracket
    raw: string       ## the identifier as written
    value: BiggestInt ## tkInt
    suffix: string    ## tkInt: 'i8, 'u32, ... (without the quote)
    strLen: int       ## tkStr: decoded length, -1 when unknown
    start, stop: int  ## offsets in the statement text
    spaceBefore: bool

  FactKind = enum fkUnknown, fkInt, fkLen, fkNil, fkNone
  Fact = object
    kind: FactKind
    value: BiggestInt ## fkInt
    typ: string       ## fkInt: "int", "int8", "int16", "int32"
    length: int       ## fkLen
    low: BiggestInt   ## fkLen: first valid index (array[2..5, T] starts at 2)
    what: string      ## fkLen: "array", "seq", "string"
    mutable: bool     ## the fact describes a `var` (it ends at an assignment)
    refType: string   ## fkNil: normalized type name ("" when unknown)
    isPtr: bool       ## fkNil: ptr (field access also crashes)

  Frame = object
    headerIndent: int
    facts: Table[string, Fact]
    function: bool
    inTry: bool
    skip: bool        ## `when false:` and opaque bodies: nothing is checked

  Stmt = object
    text: string
    origin: seq[(int, int)]  ## per character: (index into lines, 1-based column)
    first: int               ## index of the first line
    indent: int

  Val = object
    ok: bool
    v: BiggestInt
    typ: string       ## "" untyped literal, "int", "int8", ... ; "uint" disables overflow checks

  Checker = object
    lines: seq[CheckLine]
    frames: seq[Frame]
    refTypes: Table[string, HashSet[string]]     ## ref object type -> its fields
    objectFields: Table[string, HashSet[string]] ## object type -> its fields
    userFuncs: HashSet[string]
    errors, warnings: int
    stmt: Stmt
    reported: HashSet[(int, int)]                ## (line index, column) already reported

const
  HeaderWords = ["if", "elif", "else", "while", "for", "when", "case", "of", "try", "except",
                 "finally", "block", "defer", "static"]
  RoutineWords = ["proc", "func", "iterator", "template", "macro", "method", "converter"]
  ByteKeywords = ["gpu", "apu", "bit", "mem", "tran", "call", "mode", "session:"]
  WordOps = ["and", "or", "not", "xor", "div", "mod", "shl", "shr", "in", "notin", "is", "isnot",
             "of", "as"]
  SignedRanges = {"int8": (-128'i64, 127'i64), "int16": (-32768'i64, 32767'i64),
                  "int32": (-2147483648'i64, 2147483647'i64),
                  "int": (low(int64), high(int64)), "int64": (low(int64), high(int64))}.toTable
  ConvRanges = {"int8": (-128'i64, 127'i64), "int16": (-32768'i64, 32767'i64),
                "int32": (-2147483648'i64, 2147483647'i64), "char": (0'i64, 255'i64)}.toTable

# --------------------------
# Names and lexing
# --------------------------

proc normName(s: string): string =
  ## Nim identifiers: the first character is case sensitive, the rest is not and `_` is ignored.
  if s.len == 0: return s
  result.add s[0]
  for c in s[1..^1]:
    if c != '_': result.add c.toLowerAscii

const OpChars = {'=', '+', '-', '*', '/', '<', '>', '@', '$', '~', '&', '%', '|', '!', '?', '^',
                 '.', ':', '\\'}

proc decodeString(s: string, i: var int): int =
  ## `s[i]` is the opening quote of a normal string literal; returns its decoded length
  ## (-1 for escapes that are not plain one-character ones) and leaves `i` after the closing quote.
  result = 0
  inc i
  while i < s.len and s[i] != '"':
    if s[i] == '\\' and i + 1 < s.len:
      let e = s[i + 1]
      if e in {'n', 't', 'r', '\\', '"', '\'', 'a', 'b', 'e', 'f', 'v', '0'}:
        i += 2
      elif e == 'x' and i + 3 < s.len:
        i += 4
      else:
        result = -1000000
        i += 2
    else:
      inc i
    inc result
  if i < s.len: inc i
  if result < 0: result = -1

proc lex(s: string): seq[Tok] =
  var i = 0
  while i < s.len:
    let c = s[i]
    let space = i > 0 and s[i - 1] in {' ', '\t'}
    if c in {' ', '\t'}:
      inc i
    elif c == '#':
      break
    elif c == '"':
      let st = i
      if i + 2 < s.len and s[i + 1] == '"' and s[i + 2] == '"':
        let close = s.find("\"\"\"", i + 3)
        i = (if close < 0: s.len else: close + 3)
        result.add Tok(kind: tkStr, strLen: -1, start: st, stop: i, spaceBefore: space)
      else:
        let n = decodeString(s, i)
        result.add Tok(kind: tkStr, strLen: n, start: st, stop: i, spaceBefore: space)
    elif c == '\'':
      let st = i
      inc i
      while i < s.len and s[i] != '\'':
        if s[i] == '\\': inc i
        inc i
      if i < s.len: inc i
      result.add Tok(kind: tkChar, start: st, stop: i, spaceBefore: space)
    elif c in IdentStartChars:
      let st = i
      while i < s.len and s[i] in IdentChars: inc i
      let word = s[st ..< i]
      if i < s.len and s[i] == '"':
        # generalized raw string literal: r"..." / fmt"..."
        inc i
        while i < s.len:
          if s[i] == '"':
            if i + 1 < s.len and s[i + 1] == '"': i += 2; continue
            inc i
            break
          inc i
        result.add Tok(kind: tkStr, strLen: -1, start: st, stop: i, spaceBefore: space)
      else:
        result.add Tok(kind: tkIdent, text: normName(word), raw: word, start: st, stop: i,
                       spaceBefore: space)
    elif c in Digits:
      let st = i
      var isFloat = false
      if c == '0' and i + 1 < s.len and s[i + 1] in {'x', 'X', 'b', 'B', 'o', 'O'}:
        i += 2
        while i < s.len and s[i] in HexDigits + {'_'}: inc i
      else:
        while i < s.len and s[i] in Digits + {'_'}: inc i
        if i + 1 < s.len and s[i] == '.' and s[i + 1] in Digits:
          isFloat = true
          inc i
          while i < s.len and s[i] in Digits + {'_'}: inc i
        if i < s.len and s[i] in {'e', 'E'}:
          isFloat = true
          inc i
          if i < s.len and s[i] in {'+', '-'}: inc i
          while i < s.len and s[i] in Digits: inc i
      let body = s[st ..< i].replace("_", "")
      var suffix = ""
      if i < s.len and s[i] == '\'':
        let ss = i + 1
        i = ss
        while i < s.len and s[i] in IdentChars: inc i
        suffix = s[ss ..< i].toLowerAscii
      elif i < s.len and s[i] in {'i', 'u', 'f'}:
        let ss = i
        while i < s.len and s[i] in IdentChars: inc i
        suffix = s[ss ..< i].toLowerAscii
      if isFloat or suffix.startsWith("f") or suffix == "d":
        result.add Tok(kind: tkFloat, start: st, stop: i, spaceBefore: space)
      else:
        var v: BiggestInt
        var ok = true
        try:
          if body.len > 2 and body[1] in {'x', 'X'}: v = BiggestInt(parseHexInt(body))
          elif body.len > 2 and body[1] in {'b', 'B'}: v = BiggestInt(parseBinInt(body))
          elif body.len > 2 and body[1] in {'o', 'O'}: v = BiggestInt(parseOctInt(body))
          else: v = BiggestInt(parseBiggestInt(body))
        except ValueError:
          ok = false
        if ok:
          result.add Tok(kind: tkInt, value: v, suffix: suffix, start: st, stop: i, spaceBefore: space)
        else:
          result.add Tok(kind: tkFloat, start: st, stop: i, spaceBefore: space)
    elif c in {'(', '[', '{'}:
      # `{.` / `[.` / `(.` open pragmas and the like
      var t = $c
      if i + 1 < s.len and s[i + 1] == '.' and not (i + 2 < s.len and s[i + 2] == '.'):
        t.add '.'
      result.add Tok(kind: tkOpen, text: t, start: i, stop: i + t.len, spaceBefore: space)
      i += t.len
    elif c in {')', ']', '}'}:
      result.add Tok(kind: tkClose, text: $c, start: i, stop: i + 1, spaceBefore: space)
      inc i
    elif c == ',':
      result.add Tok(kind: tkComma, text: ",", start: i, stop: i + 1, spaceBefore: space)
      inc i
    elif c == ';':
      result.add Tok(kind: tkSemi, text: ";", start: i, stop: i + 1, spaceBefore: space)
      inc i
    elif c == '`':
      let st = i
      inc i
      while i < s.len and s[i] != '`': inc i
      if i < s.len: inc i
      result.add Tok(kind: tkIdent, text: "`" & s[st + 1 ..< max(st + 1, i - 1)] & "`",
                     raw: s[st ..< i], start: st, stop: i, spaceBefore: space)
    elif c in OpChars:
      let st = i
      while i < s.len and s[i] in OpChars:
        # `.}` closes a pragma
        if s[i] == '.' and i + 1 < s.len and s[i + 1] in {'}', ']', ')'} and i > st: break
        if s[i] == '.' and i + 1 < s.len and s[i + 1] in {'}', ']', ')'} and i == st:
          inc i
          break
        inc i
      result.add Tok(kind: tkOp, text: s[st ..< i], start: st, stop: i, spaceBefore: space)
    else:
      inc i

proc isWordOp(t: Tok): bool = t.kind == tkIdent and t.text in WordOps

proc matching(toks: seq[Tok], i: int): int =
  ## Index of the bracket that closes toks[i]; -1 when it is not closed.
  var depth = 0
  for j in i ..< toks.len:
    if toks[j].kind == tkOpen: inc depth
    elif toks[j].kind == tkClose:
      dec depth
      if depth == 0: return j
  -1

proc splitTop(toks: seq[Tok], a, b: int): seq[(int, int)] =
  ## Comma separated parts of toks[a ..< b] at bracket depth 0.
  var depth = 0
  var st = a
  for j in a ..< b:
    case toks[j].kind
    of tkOpen: inc depth
    of tkClose: dec depth
    of tkComma:
      if depth == 0:
        result.add (st, j)
        st = j + 1
    else: discard
  result.add (st, b)

proc findTop(toks: seq[Tok], a, b: int, op: string): int =
  var depth = 0
  for j in a ..< b:
    case toks[j].kind
    of tkOpen: inc depth
    of tkClose: dec depth
    of tkOp:
      if depth == 0 and toks[j].text == op: return j
    else: discard
  -1

# --------------------------
# Facts
# --------------------------

proc lookup(c: Checker, name: string): Fact =
  var crossed = false
  for k in countdown(c.frames.high, 0):
    let f = c.frames[k]
    if name in f.facts:
      let fact = f.facts[name]
      if crossed and fact.mutable: return Fact(kind: fkUnknown)
      return fact
    if f.function: crossed = true
  Fact(kind: fkUnknown)

proc setFact(c: var Checker, name: string, fact: Fact) =
  c.frames[^1].facts[name] = fact

proc hide(c: var Checker, name: string) =
  ## The name is unknown from here on in the current frame (a shadowing declaration or a guard).
  c.frames[^1].facts[name] = Fact(kind: fkUnknown)

proc dropMutable(c: var Checker, name: string) =
  ## A var may have been assigned: forget it in the frame that owns it.
  for k in countdown(c.frames.high, 0):
    if name in c.frames[k].facts:
      if c.frames[k].facts[name].mutable:
        c.frames[k].facts[name] = Fact(kind: fkUnknown)
      return

proc dropAllMutable(c: var Checker) =
  for k in 0 .. c.frames.high:
    for name, fact in c.frames[k].facts.mpairs:
      if fact.mutable: fact = Fact(kind: fkUnknown)

proc tracked(c: Checker, name: string): bool =
  c.lookup(name).kind != fkUnknown

# --------------------------
# Reporting
# --------------------------

proc report(c: var Checker, toks: seq[Tok], a, b: int, msg: string, notes: seq[string]) =
  let st = c.stmt
  let s = toks[a].start
  if s >= st.origin.len: return
  let (li, col) = st.origin[s]
  if (li, col) in c.reported: return
  c.reported.incl (li, col)
  var width = toks[b].stop - s
  let src = c.lines[li].source
  width = max(1, min(width, src.len - col + 1))
  var inTry = false
  for f in c.frames:
    if f.inTry: inTry = true
  var allNotes = notes
  let sev = if inTry: dg.dsWarning else: dg.dsError
  if inTry:
    allNotes.add "inside `try` this is reported as a warning; the program may catch the defect"
  dg.diagEmit(sev, c.lines[li].file, c.lines[li].line, col, msg, src, width, allNotes)
  if sev == dg.dsError or dg.gDiagWarningsAsErrors: inc c.errors
  else: inc c.warnings

# --------------------------
# Constant evaluation
# --------------------------

proc intTypeOfSuffix(s: string): string =
  case s
  of "": ""
  of "i8": "int8"
  of "i16": "int16"
  of "i32": "int32"
  of "i64", "i": "int64"
  else: "uint"

proc combine(a, b: string): string =
  if a == "": return b
  if b == "": return a
  if a == b: return a
  if a == "uint" or b == "uint": return "uint"
  if a in ["int", "int64"] and b in ["int", "int64"]: return "int"
  if a in ["int", "int64"] or b in ["int", "int64"]: return "int"
  "?"

type EvalCtx = object
  overflow: bool
  overflowMsg: string
  overflowAt: (int, int)

proc checked(op: string, x, y: BiggestInt, typ: string, ctx: var EvalCtx, at: (int, int)): Val =
  ## x op y for signed integers of `typ`; sets ctx.overflow when the result leaves the range.
  if typ == "uint" or typ == "?": return Val(ok: false)
  let t = if typ == "": "int" else: typ
  let (lo, hi) = SignedRanges[t]
  var r: BiggestInt
  var over = false
  case op
  of "+":
    if (y > 0 and x > high(int64) - y) or (y < 0 and x < low(int64) - y): over = true
    else: r = x + y
  of "-":
    if (y < 0 and x > high(int64) + y) or (y > 0 and x < low(int64) + y): over = true
    else: r = x - y
  of "*":
    if x == 0 or y == 0: r = 0
    elif x == low(int64) or y == low(int64): over = true
    elif abs(x) > high(int64) div abs(y): over = true
    else: r = x * y
  of "div":
    if y == 0: return Val(ok: false)
    if x == low(int64) and y == -1: over = true
    else: r = x div y
  of "mod":
    if y == 0: return Val(ok: false)
    r = x mod y
  else: return Val(ok: false)
  if not over and (r < lo or r > hi): over = true
  if over and not ctx.overflow:
    ctx.overflow = true
    ctx.overflowAt = at
    ctx.overflowMsg = "attempt to compute `" & $x & " " & op & " " & $y & "` in " & t &
      ", which would overflow (" & t & " is " & $lo & " .. " & $hi & ")"
  if over: return Val(ok: false)
  Val(ok: true, v: r, typ: typ)

proc evalExpr(c: Checker, toks: seq[Tok], i: var int, b: int, ctx: var EvalCtx): Val

proc evalPrimary(c: Checker, toks: seq[Tok], i: var int, b: int, ctx: var EvalCtx): Val =
  if i >= b: return Val(ok: false)
  let t = toks[i]
  case t.kind
  of tkInt:
    inc i
    return Val(ok: true, v: t.value, typ: intTypeOfSuffix(t.suffix))
  of tkOpen:
    if t.text != "(": return Val(ok: false)
    let close = matching(toks, i)
    if close < 0 or close >= b: return Val(ok: false)
    var j = i + 1
    let v = c.evalExpr(toks, j, close, ctx)
    if not v.ok or j != close: return Val(ok: false)
    i = close + 1
    return v
  of tkIdent:
    # len(a) / high(a) / low(a)
    if t.text in ["len", "high", "low"] and i + 1 < b and toks[i + 1].kind == tkOpen and
        toks[i + 1].text == "(" and not toks[i + 1].spaceBefore:
      let close = matching(toks, i + 1)
      if close == i + 3 and toks[i + 2].kind == tkIdent and t.text in ["high", "low"] and
          toks[i + 2].text in SignedRanges and c.lookup(toks[i + 2].text).kind == fkUnknown:
        # high(int8), low(int)
        let (lo, hi) = SignedRanges[toks[i + 2].text]
        i = close + 1
        return Val(ok: true, v: (if t.text == "high": hi else: lo), typ: toks[i - 2].text)
      if close == i + 3 and toks[i + 2].kind == tkIdent:
        let f = c.lookup(toks[i + 2].text)
        if f.kind == fkLen:
          i = close + 1
          case t.text
          of "len": return Val(ok: true, v: f.length, typ: "int")
          of "high": return Val(ok: true, v: f.low + f.length - 1, typ: "int")
          else: return Val(ok: true, v: f.low, typ: "int")
      return Val(ok: false)
    let f = c.lookup(t.text)
    # a.len / a.high / a.low
    if i + 2 < b + 1 and i + 2 <= b - 1 + 1 and i + 2 < toks.len and toks[i + 1].kind == tkOp and
        toks[i + 1].text == "." and toks[i + 2].kind == tkIdent and
        toks[i + 2].text in ["len", "high", "low"] and i + 2 < b:
      if f.kind != fkLen: return Val(ok: false)
      # `a.len()` is the same
      var after = i + 3
      if after + 1 < b and toks[after].kind == tkOpen and toks[after].text == "(" and
          toks[after + 1].kind == tkClose:
        after += 2
      let which = toks[i + 2].text
      i = after
      case which
      of "len": return Val(ok: true, v: f.length, typ: "int")
      of "high": return Val(ok: true, v: f.low + f.length - 1, typ: "int")
      else: return Val(ok: true, v: f.low, typ: "int")
    if f.kind == fkInt:
      # a following `.`, `[` or `(` means something else (a call, a field, an index)
      if i + 1 < b and (toks[i + 1].kind == tkOpen or (toks[i + 1].kind == tkOp and
          toks[i + 1].text == ".")):
        return Val(ok: false)
      inc i
      return Val(ok: true, v: f.value, typ: f.typ)
    return Val(ok: false)
  else:
    return Val(ok: false)

proc evalUnary(c: Checker, toks: seq[Tok], i: var int, b: int, ctx: var EvalCtx): Val =
  if i < b and toks[i].kind == tkOp and toks[i].text in ["-", "+"]:
    let neg = toks[i].text == "-"
    inc i
    # `-5` as a literal: the minimum value of a type is representable
    if neg and i < b and toks[i].kind == tkInt and toks[i].value == high(int64) + 0 and false:
      discard
    let v = c.evalUnary(toks, i, b, ctx)
    if not v.ok: return v
    if neg:
      if v.typ == "uint": return Val(ok: false)
      if v.v == low(int64): return Val(ok: false)
      return Val(ok: true, v: -v.v, typ: v.typ)
    return v
  c.evalPrimary(toks, i, b, ctx)

proc evalTerm(c: Checker, toks: seq[Tok], i: var int, b: int, ctx: var EvalCtx): Val =
  var left = c.evalUnary(toks, i, b, ctx)
  if not left.ok: return left
  while i < b:
    let t = toks[i]
    var op = ""
    if t.kind == tkOp and t.text == "*": op = "*"
    elif t.kind == tkIdent and t.text in ["div", "mod"]: op = t.text
    elif t.kind == tkOp and t.text in ["/", "%", "%%", "*%", "/%"]: return Val(ok: false)
    elif t.kind == tkIdent and t.text in ["shl", "shr"]: return Val(ok: false)
    else: break
    let at = (t.start, t.stop)
    inc i
    let right = c.evalUnary(toks, i, b, ctx)
    if not right.ok: return right
    let typ = combine(left.typ, right.typ)
    left = checked(op, left.v, right.v, typ, ctx, at)
    if not left.ok: return left
  left

proc evalExpr(c: Checker, toks: seq[Tok], i: var int, b: int, ctx: var EvalCtx): Val =
  var left = c.evalTerm(toks, i, b, ctx)
  if not left.ok: return left
  while i < b:
    let t = toks[i]
    if not (t.kind == tkOp and t.text in ["+", "-"]): break
    let at = (t.start, t.stop)
    inc i
    let right = c.evalTerm(toks, i, b, ctx)
    if not right.ok: return right
    left = checked(t.text, left.v, right.v, combine(left.typ, right.typ), ctx, at)
    if not left.ok: return left
  left

proc evalWhole(c: var Checker, toks: seq[Tok], a, b: int, report = true): Val =
  ## Value of toks[a ..< b] when the whole range is a constant integer expression.
  if a >= b: return Val(ok: false)
  var ctx: EvalCtx
  var i = a
  let v = c.evalExpr(toks, i, b, ctx)
  if ctx.overflow and report:
    # point at the operator
    var k = a
    for j in a ..< b:
      if toks[j].start == ctx.overflowAt[0]: k = j
    c.report(toks, k, k, "this arithmetic operation will overflow", @[ctx.overflowMsg])
    return Val(ok: false)
  if i != b: return Val(ok: false)
  v

# --------------------------
# Statement checks
# --------------------------

proc hasGuard(toks: seq[Tok]): bool =
  ## Short-circuit and conditional expressions decide at run time whether a part is evaluated.
  for t in toks:
    if t.kind == tkIdent and t.text in ["and", "or", "if", "case", "when", "try", "elif"]:
      return true
  false

proc checkIndexing(c: var Checker, toks: seq[Tok]) =
  for i in 0 ..< toks.len - 1:
    let t = toks[i]
    if t.kind != tkIdent: continue
    if i > 0 and toks[i - 1].kind == tkOp and toks[i - 1].text == ".": continue
    let open = toks[i + 1]
    if open.kind != tkOpen or open.text != "[" or open.spaceBefore: continue
    let f = c.lookup(t.text)
    if f.kind notin {fkLen, fkNil}: continue
    let close = matching(toks, i + 1)
    if close < 0: continue
    if f.kind == fkNil:
      if close == i + 2:
        c.report(toks, i, close, "this dereference will crash at runtime",
          @["`" & t.raw & "` is nil here: it was never given a value"])
      continue
    if close == i + 2: continue
    if splitTop(toks, i + 2, close).len != 1: continue
    let lenS = $f.length
    let hi = f.low + f.length - 1
    let range = if f.low == 0: "the length is " & lenS
                else: "valid indices are " & $f.low & " .. " & $hi
    # slices
    var dots = -1
    var dotOp = ""
    for op in ["..<", "..^", ".."]:
      let at = findTop(toks, i + 2, close, op)
      if at >= 0:
        dots = at
        dotOp = op
        break
    if dots >= 0:
      var startV = c.evalWhole(toks, i + 2, dots)
      if dots == i + 2: startV = Val(ok: true, v: f.low)
      var endV: Val
      if toks[dots + 1 .. close - 1].len > 0 and toks[dots + 1].kind == tkOp and
          toks[dots + 1].text == "^":
        let k = c.evalWhole(toks, dots + 2, close)
        if k.ok: endV = Val(ok: true, v: f.low + f.length - k.v)
      else:
        endV = c.evalWhole(toks, dots + 1, close)
        if endV.ok and dotOp == "..<": endV.v -= 1
        elif endV.ok and dotOp == "..^": endV.v = f.low + f.length - endV.v
      if startV.ok and endV.ok and endV.v >= startV.v:
        if startV.v < f.low:
          c.report(toks, i, close, "this operation will panic at runtime",
            @["range start index " & $startV.v & " out of range for " & f.what & " (" & range & ")"])
        elif endV.v > hi:
          c.report(toks, i, close, "this operation will panic at runtime",
            @["range end index " & $endV.v & " out of range for " & f.what & " (" & range & ")"])
      continue
    var idx: Val
    if toks[i + 2].kind == tkOp and toks[i + 2].text == "^":
      let k = c.evalWhole(toks, i + 3, close)
      if k.ok: idx = Val(ok: true, v: f.low + f.length - k.v)
    else:
      idx = c.evalWhole(toks, i + 2, close)
    if idx.ok and (idx.v < f.low or idx.v > hi):
      c.report(toks, i, close, "this operation will panic at runtime",
        @["index out of bounds: " & range & " but the index is " & $idx.v])

proc rightOperand(toks: seq[Tok], i: int): int =
  ## End (exclusive) of the primary operand that starts at toks[i].
  var j = i
  while j < toks.len and toks[j].kind == tkOp and toks[j].text in ["-", "+"]: inc j
  if j >= toks.len: return -1
  if toks[j].kind == tkOpen:
    let close = matching(toks, j)
    if close < 0: return -1
    return close + 1
  if toks[j].kind in {tkInt, tkIdent}:
    var k = j + 1
    # a.len
    if k + 1 < toks.len and toks[k].kind == tkOp and toks[k].text == "." and toks[k + 1].kind == tkIdent:
      k += 2
    return k
  -1

proc checkDivision(c: var Checker, toks: seq[Tok]) =
  for i in 1 ..< toks.len - 1:
    let t = toks[i]
    if t.kind != tkIdent or t.text notin ["div", "mod"]: continue
    let e = rightOperand(toks, i + 1)
    if e < 0: continue
    let v = c.evalWhole(toks, i + 1, e, report = false)
    if v.ok and v.v == 0:
      let what = if t.text == "div": "attempt to divide by zero"
                 else: "attempt to calculate the remainder with a divisor of zero"
      c.report(toks, i, e - 1, "this operation will panic at runtime", @[what])

proc checkConversions(c: var Checker, toks: seq[Tok]) =
  for i in 0 ..< toks.len - 1:
    let t = toks[i]
    if t.kind != tkIdent or t.text notin ConvRanges: continue
    if i > 0 and toks[i - 1].kind == tkOp and toks[i - 1].text == ".": continue
    if toks[i + 1].kind != tkOpen or toks[i + 1].text != "(" or toks[i + 1].spaceBefore: continue
    let close = matching(toks, i + 1)
    if close < 0: continue
    let v = c.evalWhole(toks, i + 2, close, report = false)
    if not v.ok: continue
    # a literal argument is checked by Nim itself; report only values Nim cannot see
    var literal = true
    for j in i + 2 ..< close:
      if toks[j].kind == tkIdent: literal = false
    if literal: continue
    let (lo, hi) = ConvRanges[t.text]
    if v.v < lo or v.v > hi:
      c.report(toks, i, close, "this operation will panic at runtime",
        @["value " & $v.v & " is out of range for " & t.raw & " (" & $lo & " .. " & $hi & ")"])

proc nilChecked(toks: seq[Tok], i: int): bool =
  ## toks[i] is compared with nil / tested with isNil in this statement.
  for j in 0 ..< toks.len:
    if toks[j].kind == tkIdent and toks[j].text == toks[i].text:
      if j + 2 < toks.len and toks[j + 1].kind == tkOp and toks[j + 1].text in ["==", "!="] and
          toks[j + 2].kind == tkIdent and toks[j + 2].text == "nil": return true
      if j >= 2 and toks[j - 1].kind == tkOp and toks[j - 1].text in ["==", "!="] and
          toks[j - 2].kind == tkIdent and toks[j - 2].text == "nil": return true
      if j + 2 < toks.len and toks[j + 1].kind == tkOp and toks[j + 1].text == "." and
          toks[j + 2].kind == tkIdent and toks[j + 2].text == "isNil": return true
      if j >= 2 and toks[j - 1].kind == tkOpen and toks[j - 2].kind == tkIdent and
          toks[j - 2].text == "isNil": return true
  false

proc checkNil(c: var Checker, toks: seq[Tok]) =
  for i in 0 ..< toks.len - 2:
    let t = toks[i]
    if t.kind != tkIdent: continue
    if i > 0 and toks[i - 1].kind == tkOp and toks[i - 1].text == ".": continue
    let f = c.lookup(t.text)
    if f.kind != fkNil: continue
    if not (toks[i + 1].kind == tkOp and toks[i + 1].text == "." and toks[i + 2].kind == tkIdent):
      continue
    let field = toks[i + 2].text
    var known = false
    if f.refType.len > 0 and f.refType in c.refTypes:
      known = field in c.refTypes[f.refType]
    elif f.refType.len > 0 and f.refType in c.objectFields:
      known = field in c.objectFields[f.refType]
    if not known: continue
    if nilChecked(toks, i): continue
    c.report(toks, i, i + 2, "this dereference will crash at runtime",
      @["`" & t.raw & "` is nil here: it was declared without a value and nothing assigned it since",
        "help: create the object first, for example `" &
          (if f.isPtr: t.raw & " = create(...)" else: "new(" & t.raw & ")") & "`"])

proc checkNone(c: var Checker, toks: seq[Tok]) =
  for i in 0 ..< toks.len:
    let t = toks[i]
    if t.kind != tkIdent: continue
    # o.get / o.get()
    if i + 2 < toks.len and toks[i + 1].kind == tkOp and toks[i + 1].text == "." and
        toks[i + 2].kind == tkIdent and toks[i + 2].text in ["get", "unsafeGet"] and
        not (i > 0 and toks[i - 1].kind == tkOp and toks[i - 1].text == "."):
      if c.lookup(t.text).kind == fkNone and toks[i + 2].text == "get":
        # `o.get(default)` returns the default
        if i + 3 < toks.len and toks[i + 3].kind == tkOpen and toks[i + 3].text == "(" and
            i + 4 < toks.len and toks[i + 4].kind != tkClose:
          continue
        c.report(toks, i, i + 2, "this operation will panic at runtime",
          @["called `get` on `" & t.raw & "`, which is `none`"])
    # get(o)
    if t.text == "get" and i + 3 < toks.len and toks[i + 1].kind == tkOpen and
        toks[i + 1].text == "(" and toks[i + 2].kind == tkIdent and toks[i + 3].kind == tkClose:
      if c.lookup(toks[i + 2].text).kind == fkNone:
        c.report(toks, i, i + 3, "this operation will panic at runtime",
          @["called `get` on `" & toks[i + 2].raw & "`, which is `none`"])

# --------------------------
# Declarations, assignments, invalidation
# --------------------------

proc typeOf(c: Checker, toks: seq[Tok], a, b: int): (string, bool, bool) =
  ## (ref type name, is a ref/ptr type, is ptr) for the type toks[a ..< b].
  if a >= b: return ("", false, false)
  if toks[a].kind == tkIdent and toks[a].text in ["ref", "ptr"]:
    let isPtr = toks[a].text == "ptr"
    if a + 2 == b and toks[a + 1].kind == tkIdent:
      return (toks[a + 1].text, true, isPtr)
    return ("", true, isPtr)
  if a + 1 == b and toks[a].kind == tkIdent and toks[a].text in c.refTypes:
    return (toks[a].text, true, false)
  ("", false, false)

proc literalFact(c: var Checker, toks: seq[Tok], a, b: int, immutable: bool): Fact =
  ## Fact for the initializer toks[a ..< b].
  if a >= b: return Fact(kind: fkUnknown)
  let t = toks[a]
  # array literal [..] (length fixed by its type) and @[..] (immutable only)
  var at = a
  var isSeq = false
  if t.kind == tkOp and t.text == "@" and a + 1 < b and toks[a + 1].kind == tkOpen and
      toks[a + 1].text == "[":
    at = a + 1
    isSeq = true
  if toks[at].kind == tkOpen and toks[at].text == "[" and matching(toks, at) == b - 1:
    if isSeq and not immutable: return Fact(kind: fkUnknown)
    let n = if b - 1 == at + 1: 0 else: splitTop(toks, at + 1, b - 1).len
    return Fact(kind: fkLen, length: n, low: 0, what: (if isSeq: "seq" else: "array"))
  if t.kind == tkStr and a + 1 == b and t.strLen >= 0 and immutable:
    return Fact(kind: fkLen, length: t.strLen, low: 0, what: "string")
  if immutable and t.kind == tkIdent and t.text == "none" and a + 1 < b:
    # none(int) / none[int]()
    if toks[a + 1].kind == tkOpen and matching(toks, a + 1) == b - 1: return Fact(kind: fkNone)
    if toks[a + 1].kind == tkOpen and toks[a + 1].text == "[":
      let close = matching(toks, a + 1)
      if close + 2 == b - 1 + 1 and close + 1 < b and toks[close + 1].kind == tkOpen and
          matching(toks, close + 1) == b - 1:
        return Fact(kind: fkNone)
  if immutable:
    let v = c.evalWhole(toks, a, b)
    if v.ok and v.typ != "uint":
      return Fact(kind: fkInt, value: v.v, typ: (if v.typ == "": "int" else: v.typ))
  else:
    discard c.evalWhole(toks, a, b)   # still reports an overflow in the initializer
  Fact(kind: fkUnknown)

proc arrayTypeFact(c: var Checker, toks: seq[Tok], a, b: int): Fact =
  ## array[N, T] / array[lo..hi, T]
  if a + 1 < b and toks[a].kind == tkIdent and toks[a].text == "array" and
      toks[a + 1].kind == tkOpen and toks[a + 1].text == "[" and matching(toks, a + 1) == b - 1:
    let parts = splitTop(toks, a + 2, b - 1)
    if parts.len != 2: return Fact(kind: fkUnknown)
    let (p0, p1) = parts[0]
    let dots = findTop(toks, p0, p1, "..")
    if dots >= 0:
      let lo = c.evalWhole(toks, p0, dots, report = false)
      let hi = c.evalWhole(toks, dots + 1, p1, report = false)
      if lo.ok and hi.ok and hi.v >= lo.v:
        return Fact(kind: fkLen, length: int(hi.v - lo.v + 1), low: lo.v, what: "array")
    else:
      let n = c.evalWhole(toks, p0, p1, report = false)
      if n.ok and n.v >= 0: return Fact(kind: fkLen, length: int(n.v), low: 0, what: "array")
  Fact(kind: fkUnknown)

proc declare(c: var Checker, kind: string, toks: seq[Tok], a, b: int) =
  ## `kind` is "let", "var" or "const"; toks[a ..< b] is "names [: Type] [= value]".
  let eq = findTop(toks, a, b, "=")
  let declEnd = if eq >= 0: eq else: b
  let colon = findTop(toks, a, declEnd, ":")
  let namesEnd = if colon >= 0: colon else: declEnd
  var names: seq[string]
  var depth = 0
  var isTuple = false
  for j in a ..< namesEnd:
    let t = toks[j]
    if t.kind == tkOpen:
      if t.text == "(" and depth == 0: isTuple = true
      inc depth
    elif t.kind == tkClose: dec depth
    elif t.kind == tkIdent and (depth == 0 or (isTuple and depth == 1)):
      names.add t.text
  let immutable = kind in ["let", "const"]
  var fact = Fact(kind: fkUnknown)
  if not isTuple:
    if eq >= 0:
      fact = c.literalFact(toks, eq + 1, b, immutable)
      if fact.kind == fkInt and colon >= 0:
        # `let x: int8 = 5`: the declared type decides overflow checks
        if colon + 2 == eq and toks[colon + 1].kind == tkIdent and
            toks[colon + 1].text in SignedRanges:
          fact.typ = toks[colon + 1].text
        elif colon + 1 < eq:
          fact = Fact(kind: fkUnknown)
      if fact.kind == fkUnknown and colon >= 0 and kind == "var":
        discard
      if eq + 2 == b and toks[eq + 1].kind == tkIdent and toks[eq + 1].text == "nil" and colon >= 0:
        let (rt, isRef, isPtr) = c.typeOf(toks, colon + 1, eq)
        if isRef:
          fact = Fact(kind: fkNil, refType: rt, isPtr: isPtr, mutable: not immutable)
    elif colon >= 0:
      let arr = c.arrayTypeFact(toks, colon + 1, declEnd)
      if arr.kind == fkLen:
        fact = arr
      elif kind == "var":
        let (rt, isRef, isPtr) = c.typeOf(toks, colon + 1, declEnd)
        if isRef: fact = Fact(kind: fkNil, refType: rt, isPtr: isPtr, mutable: true)
    if fact.kind == fkLen and fact.what == "array":
      fact.mutable = false
  for n in names:
    c.setFact(n, fact)

proc nameReadOnly(c: Checker, toks: seq[Tok], j: int): bool =
  ## toks[j] (a tracked mutable name) is only read here: a known field access, `[]`, a nil test.
  let t = toks[j]
  let f = c.lookup(t.text)
  if j + 2 < toks.len and toks[j + 1].kind == tkOp and toks[j + 1].text == "." and
      toks[j + 2].kind == tkIdent:
    let field = toks[j + 2].text
    if field == "isNil": return true
    if f.refType in c.refTypes and field in c.refTypes[f.refType]: return true
    if f.refType in c.objectFields and field in c.objectFields[f.refType]: return true
    return false
  if j + 1 < toks.len and toks[j + 1].kind == tkOpen and toks[j + 1].text == "[" and
      j + 2 < toks.len and toks[j + 2].kind == tkClose:
    return true
  if nilChecked(toks, j): return true
  false

proc invalidate(c: var Checker, toks: seq[Tok]) =
  ## Forget what this statement may change: vars it assigns or passes on, and everything mutable
  ## when it calls a function of the program (which may assign globals).
  for t in toks:
    if t.kind == tkIdent and t.text in c.userFuncs:
      c.dropAllMutable()
      return
  for j, t in toks:
    if t.kind != tkIdent: continue
    if j > 0 and toks[j - 1].kind == tkOp and toks[j - 1].text == ".": continue
    let f = c.lookup(t.text)
    if not f.mutable or f.kind == fkUnknown: continue
    if not c.nameReadOnly(toks, j): c.dropMutable(t.text)

proc mentioned(toks: seq[Tok]): HashSet[string] =
  for j, t in toks:
    if t.kind == tkIdent and not (j > 0 and toks[j - 1].kind == tkOp and toks[j - 1].text == "."):
      result.incl t.text

proc guardNames(c: var Checker, toks: seq[Tok]) =
  ## A comparison or a test on a tracked name decides at run time what follows: forget it here.
  var compares = false
  for t in toks:
    if (t.kind == tkOp and t.text in ["<", ">", "<=", ">=", "==", "!="]) or
        (t.kind == tkIdent and t.text in ["in", "notin", "isNil", "isSome", "isNone", "of", "is"]):
      compares = true
  if not compares: return
  for n in mentioned(toks):
    if c.tracked(n):
      if c.lookup(n).mutable: c.dropMutable(n)
      else: c.hide(n)

proc checkArithmetic(c: var Checker, toks: seq[Tok]) =
  ## Constant arithmetic that leaves its type's range (`let k: int8 = 100; echo k * 2`).
  for j in 0 ..< toks.len:
    let t = toks[j]
    if t.kind notin {tkInt, tkIdent, tkOpen}: continue
    if t.kind == tkOpen and t.text != "(": continue
    if j > 0:
      let p = toks[j - 1]
      let opStart = (p.kind == tkOp and p.text notin [".", "+", "-", "*"]) or
                    p.kind in {tkOpen, tkComma} or
                    (p.kind == tkIdent and p.text notin WordOps)
      if not opStart: continue
    var ctx: EvalCtx
    var i = j
    discard c.evalExpr(toks, i, toks.len, ctx)
    if ctx.overflow:
      var k = j
      for m in j ..< toks.len:
        if toks[m].start == ctx.overflowAt[0]: k = m
      c.report(toks, k, k, "this arithmetic operation will overflow", @[ctx.overflowMsg])

proc checkStatement(c: var Checker, toks: seq[Tok]) =
  if toks.len == 0: return
  let guarded = hasGuard(toks)
  if not guarded:
    c.checkArithmetic(toks)
    c.checkIndexing(toks)
    c.checkDivision(toks)
    c.checkConversions(toks)
    c.checkNil(toks)
    c.checkNone(toks)

# --------------------------
# Statement assembly (continuation lines) and the walk
# --------------------------

proc continues(text: string): bool =
  ## The statement goes on with the next line: an open bracket or a trailing operator/comma.
  let toks = lex(text)
  var depth = 0
  for t in toks:
    if t.kind == tkOpen: inc depth
    elif t.kind == tkClose: dec depth
  if depth > 0: return true
  if toks.len == 0: return false
  let last = toks[^1]
  if last.kind == tkComma: return true
  if last.kind == tkOp and last.text != ":" and not last.text.endsWith(".") and last.text != "*":
    return true
  if last.kind == tkIdent and last.text in ["and", "or", "not", "xor", "div", "mod", "shl", "shr",
                                             "in", "notin"]:
    return true
  false

proc headerWord(text: string): string =
  var w = ""
  for ch in text:
    if ch in IdentChars: w.add ch
    else: break
  w

proc endsWithColon(text: string): bool =
  let toks = lex(text)
  toks.len > 0 and toks[^1].kind == tkOp and toks[^1].text == ":"

proc collectTypes(c: var Checker) =
  ## Ref object types and their fields, from every type definition of the program.
  let ls = c.lines
  var i = 0
  while i < ls.len:
    var text = ls[i].text
    if text.startsWith("type "): text = text[5..^1].strip()
    let toks = lex(text)
    let eq = findTop(toks, 0, toks.len, "=")
    if eq >= 1 and toks[0].kind == tkIdent and eq + 1 < toks.len and ls[i].sym == "other":
      let name = toks[0].text
      var isRef = false
      var k = eq + 1
      if toks[k].kind == tkIdent and toks[k].text in ["ref", "ptr"]:
        isRef = true
        inc k
      if k < toks.len and toks[k].kind == tkIdent and toks[k].text == "object":
        var fields = initHashSet[string]()
        # object of Parent: inherit the parent's fields when known
        if k + 2 < toks.len and toks[k + 1].kind == tkIdent and toks[k + 1].text == "of":
          let parent = toks[k + 2].text
          if parent in c.objectFields:
            for f in c.objectFields[parent]: fields.incl f
          if parent in c.refTypes:
            for f in c.refTypes[parent]: fields.incl f
        var j = i + 1
        while j < ls.len and (ls[j].sym in ["empty", "comment"] or ls[j].indent > ls[i].indent):
          if ls[j].sym notin ["empty", "comment"]:
            var ft = ls[j].text
            if ft.startsWith("case "): ft = ft[5..^1]
            let fts = lex(ft)
            let colon = findTop(fts, 0, fts.len, ":")
            if colon > 0 and fts[0].kind == tkIdent and fts[0].text notin ["of", "else"]:
              var depth = 0
              for m in 0 ..< colon:
                if fts[m].kind == tkOpen: inc depth
                elif fts[m].kind == tkClose: dec depth
                elif fts[m].kind == tkIdent and depth == 0: fields.incl fts[m].text
            elif colon > 0 and fts[0].kind == tkIdent and fts[0].text == "of":
              discard
          inc j
        if isRef: c.refTypes[name] = fields
        else: c.objectFields[name] = fields
      elif isRef and k + 1 == toks.len and toks[k].kind == tkIdent:
        let target = toks[k].text
        c.refTypes[name] = (if target in c.objectFields: c.objectFields[target]
                            else: initHashSet[string]())
    inc i
  # `ref X` written in a declaration: X's fields are the object's
  for name, fields in c.objectFields:
    if name notin c.refTypes: discard

proc collectFunctions(c: var Checker) =
  for l in c.lines:
    if l.sym == "function":
      var n = ""
      for ch in l.text:
        if ch in IdentChars: n.add ch
        else: break
      if n.len > 0: c.userFuncs.incl normName(n)
    else:
      let w = headerWord(l.text)
      if w in RoutineWords:
        let rest = l.text[w.len..^1].strip()
        var n = ""
        for ch in rest:
          if ch in IdentChars: n.add ch
          else: break
        if n.len > 0: c.userFuncs.incl normName(n)

proc buildStmt(c: Checker, first, last: int): Stmt =
  ## Join lines first..last into one statement, remembering where each character came from.
  result.first = first
  result.indent = c.lines[first].indent
  for k in first .. last:
    let l = c.lines[k]
    if l.sym in ["empty", "comment"]: continue
    if result.text.len > 0:
      result.text.add ' '
      result.origin.add (k, l.indent + 1)
    for p, ch in l.text:
      result.text.add ch
      result.origin.add (k, l.indent + 1 + p)

proc runChecks*(lines: seq[CheckLine]): tuple[errors, warnings: int] =
  ## Check a whole program (all imported files already in order). Diagnostics go to stderr.
  var c = Checker(lines: lines)
  c.frames.add Frame(headerIndent: -1)
  c.collectTypes()
  c.collectFunctions()
  var opaqueIndent = -1
  var declSection = ""       # "let"/"var"/"const" section whose body is being read
  var declIndent = -1
  var i = 0
  while i < lines.len:
    let l = lines[i]
    if l.sym in ["empty", "comment", "nimimport", "import"]:
      inc i
      continue
    # leave finished blocks
    while c.frames.len > 1 and l.indent <= c.frames[^1].headerIndent:
      discard c.frames.pop()
    if opaqueIndent >= 0:
      if l.indent > opaqueIndent:
        inc i
        continue
      opaqueIndent = -1
    if declSection.len > 0 and l.indent <= declIndent:
      declSection = ""
    # join continuation lines
    var last = i
    var text = l.text
    while continues(text) and last + 1 < lines.len and lines[last + 1].indent > l.indent and
        lines[last + 1].sym notin ["function", "microkernel"]:
      inc last
      if lines[last].sym notin ["empty", "comment"]:
        text &= " " & lines[last].text
    c.stmt = c.buildStmt(i, last)
    let toks = lex(c.stmt.text)
    i = last + 1
    if toks.len == 0: continue
    let word = headerWord(l.text)

    # bodies that are not ordinary statements
    if l.sym == "microkernel" or word in RoutineWords or l.text == "type" or
        l.text.startsWith("type ") or word in ByteKeywords or l.text.startsWith("micro "):
      if l.text == "type" or (l.text.startsWith("type ") and endsWithColon(l.text) == false and
          not l.text.contains('=')):
        opaqueIndent = l.indent
      elif l.sym == "microkernel" or word in RoutineWords or endsWithColon(l.text) or
          l.text.startsWith("type "):
        opaqueIndent = l.indent
      if word in RoutineWords: c.dropAllMutable()
      continue

    if l.sym == "function":
      var fr = Frame(headerIndent: l.indent, function: true)
      # parameters shadow outer names
      let open = c.stmt.text.find('(')
      if open >= 0:
        for n in mentioned(lex(c.stmt.text[open..^1])):
          fr.facts[n] = Fact(kind: fkUnknown)
      fr.facts["result"] = Fact(kind: fkUnknown)
      c.frames.add fr
      continue

    if declSection.len > 0 and l.indent > declIndent:
      c.checkStatement(toks)
      c.declare(declSection, toks, 0, toks.len)
      continue

    if word in ["let", "var", "const"] and toks.len == 1:
      declSection = word
      declIndent = l.indent
      continue

    let isHeader = word in HeaderWords and endsWithColon(c.stmt.text)
    if isHeader:
      let skipBody = word == "when" and toks.len >= 3 and toks[1].kind == tkIdent and
          toks[1].text == "false"
      var parentTry = c.frames[^1].inTry
      # the header's own expression is evaluated (the condition, the loop range)
      if word notin ["else", "try", "finally", "defer", "block", "static"]:
        let body = toks[1 ..< toks.len - 1]
        if word in ["for"]:
          let inAt = block:
            var r = -1
            for j, t in body:
              if t.kind == tkIdent and t.text == "in": r = j; break
            r
          if inAt >= 0: c.checkStatement(body[inAt + 1 .. ^1])
        elif word notin ["of", "except"]:
          c.checkStatement(body)
        c.invalidate(body)
      # names tested by an if/elif/while/case/when decide the rest of the block too
      let names = mentioned(toks)
      if word in ["if", "elif", "while", "case", "when", "of", "else"]:
        for n in names:
          if c.tracked(n):
            if c.lookup(n).mutable: c.dropMutable(n)
            else: c.hide(n)
      var fr = Frame(headerIndent: l.indent, inTry: parentTry or word == "try", skip: skipBody)
      if word == "for":
        for j in 1 ..< toks.len:
          if toks[j].kind == tkIdent and toks[j].text == "in": break
          if toks[j].kind == tkIdent: fr.facts[toks[j].text] = Fact(kind: fkUnknown)
      if word == "except":
        for n in names: fr.facts[n] = Fact(kind: fkUnknown)
      if word in ["for", "while"]:
        # the body runs again after its own assignments: forget what it may change first
        var j = i
        while j < lines.len and (lines[j].sym in ["empty", "comment"] or lines[j].indent > l.indent):
          if lines[j].sym notin ["empty", "comment"]:
            c.invalidate(lex(lines[j].text))
          inc j
      if skipBody: opaqueIndent = l.indent
      c.frames.add fr
      continue

    # one-line conditionals (`if x: stmt`): only their effects count
    if word in HeaderWords or word in ["return", "raise", "yield", "break", "continue", "discard",
                                       "echo", "print", "result"] and false:
      discard
    if word in HeaderWords:
      c.guardNames(toks)
      c.invalidate(toks)
      for n in mentioned(toks):
        if c.tracked(n):
          if c.lookup(n).mutable: c.dropMutable(n)
          else: c.hide(n)
      continue

    if c.frames[^1].skip: continue

    # declarations
    if word in ["let", "var", "const"]:
      c.checkStatement(toks[1 ..< toks.len])
      c.declare(word, toks, 1, toks.len)
      continue

    # BybyLang `name = expr`: the first assignment declares a var
    let eq = findTop(toks, 0, toks.len, "=")
    if eq == 1 and toks[0].kind == tkIdent:
      let name = toks[0].text
      c.checkStatement(toks[2 ..< toks.len])
      c.invalidate(toks[2 ..< toks.len])
      var known = false
      for fr in c.frames:
        if name in fr.facts: known = true
      let prior = c.lookup(name)
      if not known:
        c.declare("var", toks, 0, toks.len)
      elif prior.kind == fkNil or prior.mutable:
        if eq + 2 == toks.len and toks[eq + 1].kind == tkIdent and toks[eq + 1].text == "nil" and
            prior.kind == fkNil:
          discard
        else:
          c.dropMutable(name)
      continue

    c.checkStatement(toks)
    if hasGuard(toks) or word in ["assert", "doAssert"]:
      c.guardNames(toks)
    c.invalidate(toks)
  (c.errors, c.warnings)

"""Sizes and mac68k layouts of Multiversal type spellings (typedef chains, arrays, structs, unions).

Rules: 68k packing aligns anything of two or more bytes to 2 and pads records to even size;
`align: power` records (the PowerPC driver structures) use natural alignment up to 4.
"""
import ast
import operator as op
import re

SCALARS = {"INTEGER": 2, "LONGINT": 4, "Byte": 1, "SignedByte": 1, "Boolean": 1, "bool": 1,
           "char": 1, "uint8_t": 1, "int8_t": 1, "uint16_t": 2, "int16_t": 2, "uint32_t": 4,
           "int32_t": 4, "uint64_t": 8, "int64_t": 8, "short": 2, "long": 4, "int": 4,
           "double": 8, "float": 4, "void": 0, "ProcPtr": 4}


BINARY = {ast.Add: op.add, ast.Sub: op.sub, ast.Mult: op.mul, ast.LShift: op.lshift, ast.RShift: op.rshift,
          ast.BitOr: op.or_, ast.BitAnd: op.and_, ast.BitXor: op.xor}
UNARY = {ast.USub: op.neg, ast.UAdd: op.pos, ast.Invert: op.invert}


class Excluded(Exception):
    """A type that names an entry dropped as guessed; the entries that use it are dropped too."""


class Types:
    """Size and mac68k layout of Multiversal type spellings."""

    def __init__(self, entries, gone=()):
        self.gone, self.files = set(gone), {e["body"].get("name"): e["file"] for e in entries}
        self.typedef, self.records, self.consts, self.ptrs, self.commons = {}, {}, {}, set(), {}
        for e in entries:
            b, k = e["body"], e["kind"]
            if k == "typedef":
                self.typedef[b["name"]] = b["type"]
            elif k in ("struct", "union"):
                # a struct may be declared in two entries: one with the members, one with size:
                self.records[b["name"]] = (k, {**self.records.get(b["name"], (k, {}))[1], **b})
            elif k == "funptr":
                self.ptrs.add(b["name"])
            elif k == "common":
                self.commons[b["name"]] = b["members"]
            elif k == "define":
                self.add_const(b["name"], b["value"])
            elif k == "enum":
                nxt = 0
                for v in b.get("values") or []:
                    nxt = self.add_const(v["name"], v["value"] if "value" in v else nxt)
        self.cache = {}

    def add_const(self, name, v):
        """Record a constant; returns the next implicit enum value, None if v is not arithmetic.

        Character-constant enums and the like are skipped: only array lengths need values, and
        layout() fails loudly on one that is missing."""
        try:
            self.consts[name] = self.const(v)
        except ValueError:
            return None
        return self.consts[name] + 1

    def const(self, v):
        """Integer value of a constant: a number or arithmetic over earlier constants.

        Only integer literals, known constant names and + - * << >> | & ^ ~ are accepted (no
        exponent, calls or attributes), and values and shifts stay below 2**64."""
        if isinstance(v, int):
            return v

        def ev(n):
            if isinstance(n, ast.Constant) and type(n.value) is int:
                r = n.value
            elif isinstance(n, ast.Name) and n.id in self.consts:
                r = self.consts[n.id]
            elif isinstance(n, ast.UnaryOp) and type(n.op) in UNARY:
                r = UNARY[type(n.op)](ev(n.operand))
            elif isinstance(n, ast.BinOp) and type(n.op) in BINARY:
                l, r = ev(n.left), ev(n.right)
                if isinstance(n.op, (ast.LShift, ast.RShift)) and not 0 <= r <= 64:
                    raise ValueError("shift by %d" % r)
                r = BINARY[type(n.op)](l, r)
            else:
                raise ValueError("unsupported syntax")
            if abs(r) >= 1 << 64:
                raise ValueError("value too large")
            return r
        try:
            return ev(ast.parse(str(v).strip(), mode="eval").body)
        except (ValueError, SyntaxError) as ex:
            raise ValueError("cannot evaluate constant %r: %s" % (v, ex))

    def size(self, t):
        return self.layout(t)[0]

    def argsize(self, t):
        """Size of a parameter or result: an array type decays to a pointer."""
        while t in self.typedef:
            t = self.typedef[t]
        return 4 if t.endswith("]") else self.size(t)

    def layout(self, t, power=False):
        """(size, alignment) of type spelling t; power selects natural PowerPC alignment."""
        t = re.sub(r"\b(const|unsigned|signed|struct)\b", "", t).strip()
        top = 4 if power else 2
        if t.endswith("*"):
            return 4, top
        m = re.fullmatch(r"(.*?)\s*\[\s*(\w+)\s*\]", t)
        if m:
            n = int(m.group(2)) if m.group(2).isdigit() else self.consts.get(m.group(2))
            if n is None:
                raise ValueError("unknown array length %r in %r" % (m.group(2), t))
            s, a = self.layout(m.group(1), power)
            return s * n, a
        if t in SCALARS:
            return SCALARS[t], min(SCALARS[t], top) or 1
        if t in self.ptrs:
            return 4, top
        if t in self.typedef:
            return self.layout(self.typedef[t], power)
        if t in self.records:
            if t not in self.cache:
                self.cache[t] = self.record(*self.records[t])
            return self.cache[t]
        if t in self.gone:
            raise Excluded(t)
        raise KeyError(t)

    def members(self, ms):
        for m in ms:
            if "common" in m:
                yield from self.members(self.commons[m["common"]])
            else:
                yield m

    def record(self, kind, body, power=None):
        """Lay out a struct or union; align: power selects natural PowerPC alignment."""
        power = body.get("align") == "power" if power is None else power
        size = align = 0
        for m in self.members(body.get("members") or []):
            s, a = self.layout(m["type"], power) if "type" in m else \
                self.record("union" if "union" in m else "struct", {"members": m.get("union") or m["struct"]}, power)
            off = 0 if kind == "union" else -(-size // a) * a
            size = max(size, s) if kind == "union" else off + s
            align = max(align, a)
        align = max(align, 1 if power else 2)
        return -(-size // align) * align, align

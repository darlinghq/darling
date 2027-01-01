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
CLEAN = re.compile(r"\b(const|unsigned|signed|struct)\b")
UNSIGNED_BASES = {"Byte", "Boolean", "bool", "char", "uint8_t", "uint16_t", "uint32_t", "uint64_t"}
BOOLEANS = {"Boolean", "bool"}
IM_BYTES = {"Byte", "char"}  # IM I-91: a one-byte value sits in the low-order byte of its word
# Signed bytes are the Pascal subrange -128..127, which compilers push as a byte (MOVE.B x,-(SP))
SIGNED_BYTES = {"SignedByte", "int8_t"}
# EXTENDED is passed by a pointer to the value; SINGLE, DOUBLE and COMP by a pointer to the value converted to
# EXTENDED (IM I-91).
EXTENDED_NAMES = {"Extended", "Extended80", "extended80", "extended96"}
CONVERTED_NAMES = {"float", "double", "comp", "comp_t"}
# One-byte enumerations that IM documents as Pascal enumerated types; its stack-slot table does not cover
# them. Multiversal spells them through SignedByte, uint8_t or char, so they are named here, before the
# spelling rules. The value is the IM citation (volume page, or chapter page).
IM_ENUMS = {
    "GrafVerb": "IM I-153: (frame, paint, erase, invert, fill)",
    "DateForm": "IM I-504: (shortDate, longDate, abbrevDate)",
    "TrapType": "IM: Operating System Utilities, Summary of the Trap Manager: (OSTrap, ToolTrap)",
    "LongDateField": "IM: Operating System Utilities 4-29 and 4-51",
    "StyledLineBreakCode": "IM: Text 5-27 and 5-81",
    "EditionOpenerVerb": "IM: Interapplication Communication 2-111 (Summary of the Edition Manager)",
    "FormatIOVerb": "IM: Interapplication Communication 2-111 (Summary of the Edition Manager)",
    # IM spells it AEInteractAllowed; Multiversal uses the later name AEInteractionAllowed
    "AEInteractionAllowed": "IM: Interapplication Communication 4-49 and 4-113 (AEInteractAllowed)",
}
# Pascal BOOLEAN is the predefined enumeration (false, true), one byte in storage (IM I-85), and its stack
# slot holds the value in the high-order byte (IM I-91). An enumeration of fewer than 128 elements is passed as a
# byte too (IM: Operating System Utilities, Trap Manager, "About the Trap Manager"). Listed in GUESS.tsv as pascal-enum1.
PASCAL_ENUM1_OFFSET = 0
# A one-byte type that is neither Boolean, nor signed, nor an IM enumeration, nor named by IM's table (UInt8, ...):
# a word with the value in the low-order byte, as for Byte. IM: Operating System Utilities, Trap Manager, "About
# the Trap Manager": Boolean, enumerations of fewer than 128 elements and subranges within -128..127 "are passed as
# signed byte values" (high-order byte), "Integer and, Char and all other enumerations and subranges are passed as
# signed word values", so an unsigned byte (0..255) is a word. Listed in GUESS.tsv as pascal-byte1.
# A signed byte (SignedByte, SInt8) is a subrange within -128..127, so it is one of the signed byte values of that
# sentence: it is pushed as a byte, and a byte pushed on an MC680x0 stack is the high-order byte of its word (the same
# chapter's note after the parameter table). A signed byte result is returned there too. Char is a word, value low.
# Table 8-1 of that chapter and IM I-91 list the value in the low-order byte instead; the prose and the processor's
# push rule are followed, as observed at our trap glue: a 68k caller of OpenMovieFile pushes fsCurPerm in the
# high-order byte beside an unrelated low-order byte. Test: test_pascal_slots_on_real_traps.
PASCAL_BYTE1_OFFSET = 1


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
        self.funptrs = {}  # the procedure pointer types (funptr entries), by name
        for e in entries:
            b, k = e["body"], e["kind"]
            if k == "typedef":
                self.typedef[b["name"]] = b["type"]
            elif k in ("struct", "union"):
                # a struct may be declared in two entries: one with the members, one with size:
                self.records[b["name"]] = (k, {**self.records.get(b["name"], (k, {}))[1], **b})
            elif k == "funptr":
                self.ptrs.add(b["name"])
                self.funptrs[b["name"]] = b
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

    def resolve(self, t):
        """Follow typedefs to the underlying spelling: (spelling, typedef names passed through)."""
        t, chain = CLEAN.sub("", t).strip(), []
        while t in self.typedef:
            if t in chain:
                raise ValueError("typedef cycle at %s" % t)
            chain.append(t)
            t = CLEAN.sub("", self.typedef[t]).strip()
        return t, chain

    def one_byte_kind(self, t):
        """Class of a one-byte scalar: boolean, enum (IM-documented), signed, byte (IM-named) or other; None if it is not one."""
        base, chain = self.resolve(t)
        if base not in SCALARS or SCALARS[base] != 1:
            return None
        names = {*chain, base}
        if names & BOOLEANS:
            return "boolean"
        if names & IM_ENUMS.keys():
            return "enum"
        if names & SIGNED_BYTES:
            return "signed"
        return "byte" if names & IM_BYTES or (not chain and base == "uint8_t") else "other"

    def slot(self, t):
        """Pascal stack slot of a parameter or result: (slot size, value offset, by pointer).

        IM Vol. I, I-90 and I-91 "Using Assembly Language": Boolean is a word with the value in bit 0 of
        the high-order byte (offset 0), and so is SignedByte (see the comment above PASCAL_BYTE1_OFFSET);
        CHAR and Byte are a word with the value in the low-order byte (offset 1); INTEGER, LONGINT and pointers
        are themselves; a record or array of up to 4 bytes is passed by value, padded to a word; a larger one by a 4-byte pointer to it (by
        pointer 1); EXTENDED likewise; SINGLE, DOUBLE and COMP by a pointer to the value converted to
        EXTENDED (by pointer 2). One-byte enumerations are covered by PASCAL_ENUM1_OFFSET."""
        base, chain = self.resolve(t)
        size, names = self.size(base), {*chain, base}
        if size == 0:
            return 0, 0, 0
        if names & EXTENDED_NAMES:
            return 4, 0, 1
        if names & CONVERTED_NAMES:
            return 4, 0, 2
        kind = self.one_byte_kind(t)
        if kind:
            return 2, {"boolean": 0, "enum": PASCAL_ENUM1_OFFSET, "signed": 0, "byte": 1, "other": PASCAL_BYTE1_OFFSET}[kind], 0
        return (size + size % 2, 0, 0) if size <= 4 else (4, 0, 1)

    def by_reference(self, t):
        """True for a Pascal argument that is passed as the 4-byte pointer to the caller's copy: a record or array of more than 4
        bytes (IM Vol. I, I-90). EXTENDED and the converted floating point types are by pointer too, but to a converted value."""
        base, chain = self.resolve(t)
        return self.slot(t)[2] == 1 and not {*chain, base} & EXTENDED_NAMES

    def layout(self, t, power=False):
        """(size, alignment) of type spelling t; power selects natural PowerPC alignment."""
        t = self.resolve(t)[0]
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

    def ctype(self, t):
        """The C type the glue declares for a value of type t: void *, a fixed-width integer, or void.

        A record of 4 bytes (Point) is passed as the integer with its memory image, as the PowerPC ABI passes it.
        Procedure pointers, other records and floating point have no glue yet and raise ValueError."""
        base, chain = self.resolve(t)
        size = self.size(base)
        if size == 0:
            return "void"
        if self.is_data_pointer(base):
            return "void *"
        if base in self.ptrs or base == "ProcPtr" or size not in (1, 2, 4) or base in ("float", "double") \
                or (base in self.records and size != 4):
            raise ValueError("%s: no glue for a %s of %d bytes" % (t, "record" if base in self.records else "value", size))
        raws = [t] + [self.typedef[c] for c in chain]
        unsigned = re.search(r"\bunsigned\b", " ".join(raws)) or {t, base, *chain} & UNSIGNED_BASES or base in self.records
        return "%sint%d_t" % ("u" if unsigned else "", size * 8)

    def places(self, kind, body, power):
        """The members of a struct or union as (member, size, alignment, offset)."""
        size = 0
        for m in self.members(body.get("members") or []):
            s, a = self.layout(m["type"], power) if "type" in m else \
                self.record("union" if "union" in m else "struct", {"members": m.get("union") or m["struct"]}, power)
            off = 0 if kind == "union" else -(-size // a) * a
            size = max(size, s) if kind == "union" else off + s
            yield m, s, a, off

    def record(self, kind, body, power=None):
        """Lay out a struct or union; align: power selects natural PowerPC alignment."""
        power = body.get("align") == "power" if power is None else power
        size = 0
        align = 1 if power else 2
        for _, s, a, off in self.places(kind, body, power):
            size = max(size, s) if kind == "union" else off + s
            align = max(align, a)
        return -(-size // align) * align, align

    def is_data_pointer(self, t):
        """True for a pointer to data. A procedure pointer (ProcPtr, a funptr) is not: it holds code."""
        return self.resolve(t)[0].endswith("*")

    def member(self, t, name):
        """(offset, resolved type) of the member called name of record t (a member of a nested record is not looked for)."""
        kind, body = self.records[self.resolve(t)[0]]
        for m, _, _, off in self.places(kind, body, body.get("align") == "power"):
            if m.get("name") == name and "type" in m:
                return off, self.resolve(m["type"])[0]
        raise KeyError("%s has no member %s" % (t, name))

    def has_trailing_array(self, t):
        """True when the last member of record t is an array of one element (Byte[1]): the record is the head of a block that is longer
        than the record, so a copy of sizeof(record) bytes is not the whole of what a pointer to it points at."""
        kind, body = self.records[self.resolve(t)[0]]
        members = list(self.members(body.get("members") or []))
        return bool(members) and "type" in members[-1] and re.search(r"\[1\]$", members[-1]["type"]) is not None

    def pointer_fields(self, t):
        """The data pointers in record t, nested records and every member of a union included, as (offset, path).

        The path is the C designator below t (`ioParam.ioNamePtr`). A pointer in an array, or an array of records that
        hold pointers, has no single offset to translate and raises."""
        kind, body = self.records[self.resolve(t)[0]]
        found = []
        for m, _, _, off in self.places(kind, body, body.get("align") == "power"):
            if "type" not in m:
                raise ValueError("%s has an anonymous member: not supported" % t)
            base = self.resolve(m["type"])[0]
            elem = self.resolve(re.sub(r"\s*\[.*\]$", "", base))[0]
            if elem != base and (self.is_data_pointer(elem) or (elem in self.records and self.pointer_fields(elem))):
                raise ValueError("%s.%s is an array of pointers or of records with pointers: not supported" % (t, m["name"]))
            if self.is_data_pointer(base):
                found.append((off, m["name"]))
            elif base in self.records:
                found += [(off + o, m["name"] + "." + n) for o, n in self.pointer_fields(base)]
        return found

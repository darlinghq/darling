"""guard.py <module.ll> [--demangler <swift-demangle>]: make every member of a class check the object it is given.

No imported name shows which class a class inherits from. Where the declarations here miss a relation that the
application was built with, it calls a member of one class on an object of another, and the compiled member would use
that object's table and fields as its own: a call of an unrelated function. This adds to each exported function of the
module that takes a class or an object of a class as self (dispatch thunks, and the members without one) a call that
stops the program, with a message, unless self is of that class or of a subclass. It rewrites the LLVM IR in place."""
import argparse, re, subprocess

DEFINE = re.compile(r'^define (?P<head>[^@]*)@"?(?P<name>[^"(]+)"?\((?P<args>.*)\)(?P<tail>[^)]*)\{$')
SELF = re.compile(r"\bswiftself\b[^,%]*(?:\([^)]*\))?[^,%]*(%[\w.\"-]+)")
NOMINAL = re.compile(r'^@"(\$s[^"]*[COVP])M[np]" =', re.M)
PRIVATE = {"internal", "private", "hidden", "linkonce", "linkonce_odr", "weak", "weak_odr", "available_externally"}
# Class members that take the class itself, not an object: static and class members, and allocating initialisers.
ON_THE_CLASS = re.compile(r"(Z|fC)(Tj)?$")


def guard(text, demangle):
    nominal = sorted(NOMINAL.findall(text), key=len, reverse=True)
    names, out, count = [], [], 0
    pending = None
    for line in text.split("\n"):
        out.append(line)
        if pending is not None:
            # The first line of the body: after its label, if it has one.
            if line.endswith(":") or re.match(r"^[\w.$\"-]+:", line):
                out.append(pending)
            else:
                out.insert(len(out) - 1, pending)
            pending = None
            continue
        m = DEFINE.match(line)
        if not m or PRIVATE & set(m["head"].split()):
            continue
        name = m["name"]
        self_value = SELF.search(m["args"])
        owner = next((n for n in nominal if name.startswith(n)), None)
        # TW: protocol witnesses take a pointer to self. fD, fd: deallocation, which the runtime calls.
        if not owner or not owner.endswith("C") or name.endswith(("TW", "fD", "fd")):
            continue
        if not self_value:
            # Metadata accessors take no self. A thunk always does: if none is seen, the IR is not what this reads.
            if name.endswith("Tj"):
                raise SystemExit("guard.py: no self found for the dispatch thunk %s" % name)
            continue
        label = "@.guard.%d" % count
        count += 1
        names.append((label, name))
        pending = '  call void @ask_guard(ptr %s, ptr @"%sMn", i32 %d, ptr %s)' % (
            self_value[1], owner, bool(ON_THE_CLASS.search(name)), label)
    if not count:
        return text, 0
    readable = demangle([n for _, n in names])
    for (label, _), what in zip(names, readable):
        data = what.encode()
        encoded = "".join(chr(b) if 32 <= b < 127 and b not in b'"\\' else "\\%02X" % b for b in data)
        out.append('%s = private unnamed_addr constant [%d x i8] c"%s\\00"' % (label, len(data) + 1, encoded))
    out.append("declare void @ask_guard(ptr, ptr, i32, ptr)\n")
    return "\n".join(out), count


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("ir")
    parser.add_argument("--demangler")
    args = parser.parse_args()

    def demangle(names):
        if not args.demangler:
            return names
        out = subprocess.run([args.demangler, "--simplified"], input="\n".join(names), capture_output=True, text=True, check=True)
        return out.stdout.splitlines()

    with open(args.ir) as f:
        text, count = guard(f.read(), demangle)
    if not count:
        raise SystemExit("guard.py: nothing to guard in %s" % args.ir)
    with open(args.ir, "w") as f:
        f.write(text)
    print("guard.py: %d functions guarded" % count)


if __name__ == "__main__":
    main()

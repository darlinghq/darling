"""guard.py <module.ll> [--demangler <swift-demangle>] [--names <names.txt>]: make every member of a class check the object it is given.

No imported name shows which class a class inherits from. Where the declarations here miss a relation that the
application was built with, it calls a member of one class on an object of another, and the compiled member would use
that object's table and fields as its own: a call of an unrelated function. This adds to each exported function of the
module that takes a class or an object of a class as self (dispatch thunks, and the members without one) a call that
stops the program, with a message, unless self is of that class or of a subclass. The witnesses of a class's protocol
conformances check the class they are used for. It rewrites the LLVM IR in place.

The module must be compiled with -disable-llvm-merge-functions-pass: merged, one class's member is a jump to the equal
member of another class, and the second check stops a correct call. This fails on such a jump, on a line it cannot
read, and on an imported member of a class that takes self and got no check."""
import argparse, re, subprocess

import tables

DEFINE = re.compile(r'^define (?P<head>[^@]*)@"?(?P<name>[^"(]+)"?\((?P<args>.*)\)(?P<tail>[^)]*)\{$')
ALIAS = re.compile(r'^@"?([^" ]+)"? = .*?\balias\b.*, ptr @"?([^" ,]+)"?')
CALL = re.compile(r'\b(?:call|invoke)\b[^@]*@"?([^"( ]+)"?\(')
NOMINAL = re.compile(r'^@"(\$s[^"]*[COVP])M[np]" =', re.M)
PRIVATE = {"internal", "private", "hidden", "linkonce", "linkonce_odr", "weak", "weak_odr", "available_externally"}
# Of a class's imported functions, these take no self: metadata accessors and deallocation, which the runtime calls.
EXEMPT = ("Ma", "Mu", "fD", "fd")
# Class members that take the class itself, not an object: static and class members, and allocating initialisers.
ON_THE_CLASS = re.compile(r"(Z|fC)(Tj)?$")


def self_of(parameters):
    """The value of the swiftself parameter, whose attributes may hold commas and parentheses."""
    depth, start = 0, 0
    for end, c in enumerate(parameters + ","):
        depth += (c == "(") - (c == ")")
        if c == "," and not depth:
            parameter, start = parameters[start:end], end + 1
            if re.search(r"\bswiftself\b", parameter):
                return parameter.split()[-1]
    return None


def ancestors():
    """The mangled name of each class declared to have a superclass in AppStoreKit, and of that one."""
    mangle = lambda name: "$s11AppStoreKit%d%sC" % (len(name), name)
    return {mangle(c): mangle(s) for (module, c), s in tables.SUPERCLASS.items() if (module, s) in tables.SUPERCLASS}


def guard(text, demangle, required=()):
    nominal = sorted(NOMINAL.findall(text), key=len, reverse=True)
    parents = ancestors()

    def owner_of(name):
        owner = next((n for n in nominal if name.startswith(n)), None)
        return owner if owner and owner.endswith("C") else None

    names, out, count = [], [], 0
    owners, calls, aliases = {}, {}, []  # guarded function -> class; function -> what it calls
    pending = function = None
    for line in text.split("\n"):
        out.append(line)
        if pending is not None:
            # The first line of the body: after its label, if it has one.
            if line.endswith(":") or re.match(r"^[\w.$\"-]+:", line):
                out.append(pending)
                pending = None
                continue
            out.insert(len(out) - 1, pending)
            pending = None
        if function is not None:
            if line == "}":
                function = None
            else:
                calls[function].update(CALL.findall(line))
            continue
        alias = ALIAS.match(line)
        if alias:
            aliases.append(alias.groups())
        if not line.startswith("define "):
            continue
        m = DEFINE.match(line)
        if not m:
            raise SystemExit("guard.py: cannot read %s" % line)
        function = name = m["name"]
        calls[name] = set()
        owner = owner_of(name)
        # fD, fd: deallocation, which the runtime calls.
        if not owner or name.endswith(("fD", "fd")):
            continue
        if name.endswith("TW"):
            # A witness is reached through a table, whatever its linkage. Its self can be a pointer to the object, but
            # it always gets the class the conformance is used for, as %Self.
            self_value, on_the_class = "%Self" if re.search(r"%Self\b", m["args"]) else None, True
        elif PRIVATE & set(m["head"].split()):
            continue
        else:
            self_value, on_the_class = self_of(m["args"]), bool(ON_THE_CLASS.search(name))
        if not self_value:
            # Metadata accessors take no self. A thunk or witness always does: else the IR is not what this reads.
            if name.endswith(("Tj", "TW")):
                raise SystemExit("guard.py: no self found for %s" % name)
            continue
        label = "@.guard.%d" % count
        count += 1
        names.append((label, name))
        owners[name] = owner
        pending = '  call void @ask_guard(ptr %s, ptr @"%sMn", i32 %d, ptr %s)' % (self_value, owner, on_the_class, label)
    unguarded = [n for n in required
                 if (n in calls or n in {a for a, target in aliases if target in calls})
                 and owner_of(n) and not n.endswith(EXEMPT) and n not in owners]
    if unguarded:
        raise SystemExit("guard.py: %d imported members of classes have no check: %s" % (len(unguarded), " ".join(unguarded[:5])))
    for name, owner in owners.items():
        allowed = {owner}
        while owner in parents:
            owner = parents[owner]
            allowed.add(owner)
        for called in calls[name]:
            if called in owners and owners[called] not in allowed:
                raise SystemExit("guard.py: %s jumps to %s, a member of a class it does not inherit from" % (name, called))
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
    parser.add_argument("--names")
    args = parser.parse_args()

    def demangle(names):
        if not args.demangler:
            return names
        out = subprocess.run([args.demangler, "--simplified"], input="\n".join(names), capture_output=True, text=True, check=True)
        return out.stdout.splitlines()

    required = []
    if args.names:
        with open(args.names) as f:
            required = [line.split()[0][1:] for line in f if line.startswith("_")]
    with open(args.ir) as f:
        text, count = guard(f.read(), demangle, required)
    if not count:
        raise SystemExit("guard.py: nothing to guard in %s" % args.ir)
    with open(args.ir, "w") as f:
        f.write(text)
    print("guard.py: %d functions guarded" % count)


if __name__ == "__main__":
    main()

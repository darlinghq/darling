"""compare.py <names.txt> <exported> [--llvm-nm PATH]: names of the list that our build does not export, by kind.

<exported> is the library or an object file built from OUR sources. Never give it an Apple file.
Lines of the list that start with # are comments.
Raw names are compared. Exit 1 if a name is missing, 2 if a list is empty.
"""
import collections, re, subprocess, sys

# By the end of the raw name; the first match wins.
KINDS = [(r"^_OBJC_", "Objective-C class"), (r"^_(?!\$s)", "C name"), (r"Tj$", "dispatch thunk"), (r"Tq$", "method descriptor"),
         (r"Ma$", "metadata accessor"), (r"Mn$", "type descriptor"), (r"Mp$", "protocol descriptor"), (r"Mu$", "method lookup"),
         (r"Mm$", "metaclass"), (r"Mc$", "conformance descriptor"), (r"WP$", "witness table"), (r"WC$", "enum case"),
         (r"Tb$", "base conformance"), (r"Tn$", "associated conformance"), (r"Tl$", "associated type"), (r"MQ$", "opaque type descriptor"),
         (r"Tu$", "async function pointer"), (r"MV$", "property descriptor"), (r"vgZ?$|igZ?$", "getter"), (r"vsZ?$|isZ?$", "setter"),
         (r"vMZ?$|iMZ?$", "modify"), (r"fC$", "allocating init"), (r"fc$", "init"), (r"F[Z]?$", "function"), (r"", "other")]


def kind(name):
    return next(label for pattern, label in KINDS if re.search(pattern, name))


def main():
    args = sys.argv[1:]
    nm = "llvm-nm"
    if "--llvm-nm" in args:
        i = args.index("--llvm-nm")
        nm = args[i + 1]
        del args[i:i + 2]
    wanted = [l.split("\t")[0] for l in open(args[0]).read().splitlines() if l and not l.startswith("#")]
    out = subprocess.run([nm, "-gUj", args[1]], capture_output=True, text=True, check=True).stdout
    # A library with several architectures is listed one after the other, each under a heading; every one must be complete.
    slices = {"": set()}
    current = ""
    for line in out.splitlines():
        heading = re.search(r"\(for architecture (\w+)\):$", line)
        if heading:
            current = heading[1]
            slices[current] = set()
        elif line:
            slices[current].add(line.strip())
    if len(slices) > 1:
        del slices[""]
    if not wanted or not all(slices.values()):
        print("empty list: %d wanted, exported %s" % (len(wanted), {a: len(h) for a, h in slices.items()}))
        sys.exit(2)
    failed = False
    for arch, have in slices.items():
        missing = [n for n in wanted if n not in have]
        total = collections.Counter(map(kind, wanted))
        for label, count in collections.Counter(map(kind, missing)).most_common():
            print("missing %4d of %4d  %s" % (count, total[label], label))
        print("%s wanted %d, matched %d, missing %d" % (arch, len(wanted), len(wanted) - len(missing), len(missing)))
        if missing:
            print("\n".join(missing))
            failed = True
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()

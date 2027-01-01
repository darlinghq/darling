"""show.py [--demangler <swift-demangle>]: print the Swift source that the build generates, for a reader.

The build writes the same text to its build directory. Nothing is written here outside a temporary directory."""
import argparse, os, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--demangler", default=shutil.which("swift-demangle"))
    args = parser.parse_args()
    if not args.demangler or not os.path.exists(args.demangler):
        raise SystemExit("show.py: no swift-demangle; name the one of a Swift toolchain with --demangler")
    with tempfile.TemporaryDirectory() as out:
        subprocess.run([sys.executable, "-B", os.path.join(HERE, "generate.py"), "--names", os.path.join(HERE, "names.txt"),
                        "--hand", os.path.join(HERE, "..", "hand"), "--demangler", args.demangler, "--out", out],
                       check=True, stdout=sys.stderr)
        with open(os.path.join(out, "AppStoreKit.swift")) as f:
            sys.stdout.write(f.read())


if __name__ == "__main__":
    main()

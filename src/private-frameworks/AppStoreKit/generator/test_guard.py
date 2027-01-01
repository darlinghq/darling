"""test_guard.py --toolchain <swift usr dir>: run guard.py and src/ASKGuard.c on two small libraries, on the host.

The caller is built against a library in which Flow is a subclass of Base and linked with one in which the two are
unrelated, as an application is against macOS and against the declarations here."""
import argparse, os, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
BASE = """public protocol Shown { func shown() -> Int }
open class Base: Shown {
    open var kept: AnyObject?
    public func shown() -> Int { 4 }
    public init() {}
    open func a() -> Int { 1 }
    public final var f: Int { 7 }
    open func slow() async -> Int { 5 }
    public class func make() -> Base { Base() }
}
"""
REAL = BASE + "open class Flow: Base { public override init() { super.init() } }\n"
# Flow.kept is the same code as Base.kept, which the compiler would merge: a correct call must still pass.
OURS = BASE + """open class Flow { open var kept: AnyObject?; public init() {}; public struct Inner { public init() {}; public func c() -> Int { 3 } } }
public final class Box<T> { public init() {}; public func g() -> Int { 9 } }
"""
CALLER = """import Lib
let flow: Base = Flow()
func use<T: Shown>(_ value: T) -> Int { value.shown() }
switch CommandLine.arguments[1] {
case "method": _ = flow.a()
case "final": _ = flow.f
case "static": _ = type(of: flow).make()
case "async": _ = await flow.slow()
case "witness": _ = use(Flow())
default: fatalError()
}
"""
PASSES = """import Lib
final class Mine: Base {}
let mine: Base = Mine()
let total = mine.a() + mine.f + Box<Int>().g() + Flow.Inner().c() + type(of: mine).make().a()
let other = Flow()
other.kept = mine
mine.kept = other
func use<T: Shown>(_ value: T) -> Int { value.shown() }
print(total + use(Mine()), other.kept === mine && mine.kept === other, await mine.slow())
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--toolchain", required=True)
    usr = parser.parse_args().toolchain

    def run(*command, **options):
        return subprocess.run(command, capture_output=True, text=True, cwd=work, **options)

    def build(tool, *arguments):
        result = run(os.path.join(usr, "bin", tool), *arguments)
        if result.returncode:
            raise SystemExit("test_guard.py: %s failed:\n%s" % (tool, result.stderr))

    def library(name, source):
        os.makedirs(os.path.join(work, name))
        with open(os.path.join(work, name + ".swift"), "w") as f:
            f.write(source)
        flags = ["-module-name", "Lib", "-enable-library-evolution", "-parse-as-library", "-wmo", "-O",
                 "-Xfrontend", "-disable-llvm-merge-functions-pass"]
        build("swiftc", "-emit-module", *flags, name + ".swift", "-emit-module-path", name + "/Lib.swiftmodule")
        return flags

    with tempfile.TemporaryDirectory() as work:
        flags = library("real", REAL)
        build("swiftc", "-emit-library", *flags, "real.swift", "-o", "real/libLib.so")
        flags = library("ours", OURS)
        build("swiftc", "-emit-ir", *flags, "ours.swift", "-o", "ours.ll")
        guarded = run(sys.executable, "-B", os.path.join(HERE, "guard.py"), "ours.ll", "--demangler", os.path.join(usr, "bin", "swift-demangle"))
        if guarded.returncode:
            raise SystemExit(guarded.stderr)
        build("clang", "-c", "-O2", "-Xclang", "-disable-llvm-passes", "ours.ll", "-o", "ours.o")
        build("clang", "-c", "-O2", os.path.join(HERE, "..", "src", "ASKGuard.c"), "-o", "guard.o")
        build("swiftc", "-emit-library", "ours.o", "guard.o", "-o", "ours/libLib.so")
        failures = []
        environment = dict(os.environ, LD_LIBRARY_PATH=os.path.join(work, "ours"))
        for name, source, module in (("caller", CALLER, "real"), ("passes", PASSES, "ours")):
            with open(os.path.join(work, name + ".swift"), "w") as f:
                f.write(source)
            build("swiftc", "-I", module, "-module-name", name, name + ".swift", "-L", "ours", "-lLib", "-o", name)
        for case in ("method", "final", "static", "async", "witness"):
            result = run("./caller", case, env=environment)
            if result.returncode >= 0 or "was called on an object of another class" not in result.stderr:
                failures.append("%s: not stopped (status %d)" % (case, result.returncode))
        result = run("./passes", env=environment)
        if result.returncode or result.stdout.split() != ["25", "true", "5"]:
            failures.append("legitimate calls: status %d, %r %r" % (result.returncode, result.stdout, result.stderr[-300:]))
    print("\n".join(failures) or "test_guard.py: wrong calls stop, right ones pass")
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Host-side checks of tools/darling-valgrind: it builds the emulator command and
passes the program, with its arguments, to the darling launcher."""

import os
import subprocess
import sys
import tempfile

script = os.path.abspath(sys.argv[1])
machine = os.uname().machine
arch = {"x86_64": "X86_64", "amd64": "X86_64", "aarch64": "ARM64", "arm64": "ARM64"}.get(machine)
if arch is None:
    print(f"SKIP: unsupported host architecture {machine}")
    sys.exit(77)

failures = 0

def check(ok, what):
    global failures
    print(f"{'PASS' if ok else 'FAIL'}: {what}")
    if not ok:
        failures += 1

with tempfile.TemporaryDirectory(prefix="darling-valgrind-test-") as tmp:
    bindir = os.path.join(tmp, "bin")
    os.mkdir(bindir)
    args_file = os.path.join(tmp, "args")
    launcher = os.path.join(bindir, "darling")
    valgrind = os.path.join(bindir, "valgrind")
    for path, body in (
        (launcher, "#!/bin/sh\nprintf '%s\\n' \"$@\" > \"$ARGS_FILE\"\n"),
        (valgrind, "#!/bin/sh\nexit 99\n"),
    ):
        with open(path, "w", encoding="utf-8") as f:
            f.write(body)
        os.chmod(path, 0o755)

    env = os.environ.copy()
    env["PATH"] = f"{bindir}:{env.get('PATH', '/usr/bin:/bin')}"
    env["ARGS_FILE"] = args_file
    env.pop("VALGRIND_LIB", None)
    env.pop("DARLING_LAUNCHER", None)

    def run(args, extra=None):
        if os.path.exists(args_file):
            os.unlink(args_file)
        run_env = env.copy()
        if extra:
            run_env.update(extra)
        result = subprocess.run([script, *args], env=run_env, capture_output=True, text=True)
        recorded = []
        if os.path.exists(args_file):
            with open(args_file, encoding="utf-8") as f:
                recorded = f.read().splitlines()
        return result, recorded

    result, argv = run(["/bin/echo", "hello"])
    emu = f"/usr/bin/env TMPDIR=/tmp {valgrind}"
    check(result.returncode == 0 and argv == [
        "shell", "/usr/bin/env",
        f"DARLING_EMULATOR_{arch}={emu}",
        f"DARLING_EMULATOR_{arch}_REPLACE_NATIVE=1",
        "/bin/echo", "hello"], "default invocation and argument boundaries")

    result, argv = run(["--tool=memcheck", "--log-file=vg.log", "--", "/bin/echo", "hello world"])
    emu = f"/usr/bin/env TMPDIR=/tmp {valgrind} --tool=memcheck --log-file=vg.log"
    check(result.returncode == 0 and argv == [
        "shell", "/usr/bin/env",
        f"DARLING_EMULATOR_{arch}={emu}",
        f"DARLING_EMULATOR_{arch}_REPLACE_NATIVE=1",
        "/bin/echo", "hello world"], "Valgrind options before -- and an argument with a space")

    result, argv = run(["--tool=memcheck", "/bin/echo"])
    emu = f"/usr/bin/env TMPDIR=/tmp {valgrind} --tool=memcheck"
    check(result.returncode == 0 and argv == [
        "shell", "/usr/bin/env",
        f"DARLING_EMULATOR_{arch}={emu}",
        f"DARLING_EMULATOR_{arch}_REPLACE_NATIVE=1",
        "/bin/echo"], "Valgrind options without --")

    result, argv = run(["/bin/echo"], {"VALGRIND_LIB": "/opt/valgrind/lib"})
    emu = f"/usr/bin/env TMPDIR=/tmp VALGRIND_LIB=/opt/valgrind/lib {valgrind}"
    check(result.returncode == 0 and argv == [
        "shell", "/usr/bin/env",
        f"DARLING_EMULATOR_{arch}={emu}",
        f"DARLING_EMULATOR_{arch}_REPLACE_NATIVE=1",
        "/bin/echo"], "VALGRIND_LIB is passed to Valgrind")

    result, argv = run(["--tool=memcheck"])
    check(result.returncode == 2 and argv == [], "no program is a usage error")

    result, argv = run(["--log-file=/tmp/a b", "/bin/echo"])
    check(result.returncode == 1 and argv == [], "white space in a Valgrind option is refused")

    result, argv = run(["/bin/echo"], {"PATH": "/nonexistent", "VALGRIND": valgrind})
    check(result.returncode != 0 and argv == [] and "cannot find" in result.stderr, "missing launcher is reported")

print("FAILED" if failures else "all passed")
sys.exit(1 if failures else 0)

#!/usr/bin/env python3
"""Checks that hostlib-gen.py describes a structure with its real 32-bit size or refuses, never a wrong size.

With x86 C library headers it must succeed; with another architecture's it must stop and say so. Run it by hand, as the
generator is; it needs what the generator needs and a C compiler.
"""

import os
import re
import subprocess
import sys
import tempfile

GEN = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../src/startup/mldr/emu/hostlib/hostlib-gen.py")

with tempfile.TemporaryDirectory() as tmp:
    def write(name, text):
        with open(os.path.join(tmp, name), "w") as fh:
            fh.write(text)
        return os.path.join(tmp, name)

    # i386 and ppc32: long 4, pointer 4, int64_t 8. x86_64: 8 each.
    write("probe.h", "#include <stdint.h>\nstruct probe { long l; void *p; int64_t i; };\nvoid probe_take(struct probe *);\n")
    source = write("probe.c", '#include "probe.h"\nvoid probe_take(struct probe *p) { (void)p; }\n')
    subprocess.run(["cc", "-shared", "-fPIC", "-o", os.path.join(tmp, "libprobe.so"), source], check=True,
                   env={k: v for k, v in os.environ.items() if k != "CPATH"})  # CPATH is for the generator only
    config = write("probe.hostlib", "library probe\nsoname libprobe.so\ncflags -I%s\ninclude <probe.h>\n" % tmp)
    out = os.path.join(tmp, "probe.gen.c")
    run = subprocess.run([sys.executable, GEN, config, out], env=dict(os.environ, HOSTLIB_GEN_LIBDIR=tmp),
                         capture_output=True, text=True)
    if run.returncode:
        if not run.stderr.startswith("hostlib-gen: ") or "x86 C library headers are missing" not in run.stderr:
            sys.exit("FAIL: the generator failed for another reason: " + run.stderr)
        print("PASS: refused, the C library headers are not x86 ones")
        sys.exit(0)
    with open(out) as fh:
        row = re.search(r"EMU_HL_STRUCT.*\{ (\d+), (\d+), (\d+) \}, \{.*/\* struct probe \*/", fh.read())
    sizes = tuple(map(int, row.groups()))
    if sizes != (16, 24, 16):
        sys.exit("FAIL: struct probe is %s bytes for i386, x86_64 and ppc32, not (16, 24, 16)" % (sizes,))
    print("PASS: struct probe is (16, 24, 16)")

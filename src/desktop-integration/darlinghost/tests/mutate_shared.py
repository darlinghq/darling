#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Plants one defect at a time in a private copy of include/dh_shared.h and runs tests/shared.sh on it.
Usage: mutate_shared.py DIR [--host arm64|x86_64] [NAME...]. DIR is src/desktop-integration/darlinghost of a tree.
Ends 1 if a defect is not red, or if the unchanged header is not green. no-barrier must stay green: the shared side is volatile, so no test can see it."""
import shutil, subprocess, sys, tempfile
from pathlib import Path

args = sys.argv[1:]
if not args: sys.exit(__doc__)
D = Path(args.pop(0)).resolve(); arch = subprocess.run(["bash", "-c", '. "$1/src/startup/mldr/macos/host/host_arch.sh" && echo $HOST_ARCH', "sh", str(D.parents[2])], capture_output=True, text=True).stdout.strip()  # the native host, never a translated one
if args[:1] == ["--host"]: arch = args[1]; args = args[2:]
H = (D / "include/dh_shared.h").read_text()
IN, ZERO = H.index("static inline void dh_shared_in("), H.index("static inline void dh_shared_zero(")
OUT_PART, IN_PART, ZERO_PART = (0, IN), (IN, ZERO), (ZERO, len(H))

def sub(part, old, new):  # the first match inside one function; it must be there
    lo, hi = part
    if old not in H[lo:hi]: sys.exit("no match in dh_shared.h, adapt the defect: " + old)
    return H[:lo] + H[lo:hi].replace(old, new, 1) + H[hi:]

def everywhere(h, *pairs):
    for old, new in pairs:
        if old not in h: sys.exit("no match in dh_shared.h, adapt the defect: " + old)
        h = h.replace(old, new)
    return h

HEAD_OUT = "\tfor (; n && ((uintptr_t)s & (DH_SHARED_WORD - 1)); n--) *d++ = *s++;\n"
HEAD_IN = "\tfor (; n && ((uintptr_t)d & (DH_SHARED_WORD - 1)); n--) *d++ = *s++;\n"
HEAD_ZERO = "\tfor (; n && ((uintptr_t)d & (DH_SHARED_WORD - 1)); n--) *d++ = 0;\n"
TAIL = "\tfor (; n; n--) *d++ = *s++;\n"
RAN, OBJ = "ran and every case passed", "the object code has no call"
DEFECTS = [  # name, header, the case that must be red (None: must stay green)
    ("out-no-head", sub(OUT_PART, HEAD_OUT, ""), RAN),
    ("in-no-head", sub(IN_PART, HEAD_IN, ""), RAN),
    ("zero-no-head", sub(ZERO_PART, HEAD_ZERO, ""), RAN),
    ("out-align-private", sub(OUT_PART, "(uintptr_t)s & (DH_SHARED_WORD", "(uintptr_t)d & (DH_SHARED_WORD"), RAN),
    ("in-align-private", sub(IN_PART, "(uintptr_t)d & (DH_SHARED_WORD", "(uintptr_t)s & (DH_SHARED_WORD"), RAN),
    ("out-half-align", sub(OUT_PART, "((uintptr_t)s & (DH_SHARED_WORD - 1))", "((uintptr_t)s & 3)"), RAN),
    ("out-tail-word", sub(OUT_PART, TAIL, "\tif (n) { size_t w = *(const volatile size_t *)s; __builtin_memcpy(d, &w, n); }\n"), OBJ),
    ("out-read-one-past", sub(OUT_PART, TAIL, TAIL + "\t{ uint8_t x = *(const volatile uint8_t *)s; (void)x; }\n"), RAN), # only the edge case of shared_test sees it
    ("out-not-volatile", everywhere(H, ("const volatile", "const")), RAN),
    ("in-not-volatile", everywhere(H, ("(volatile", "("), ("\tvolatile", "\t")), RAN),
    ("out-no-tail", sub(OUT_PART, TAIL, ""), RAN),
    ("in-no-tail", sub(IN_PART, TAIL, ""), RAN),
    ("out-memcpy", sub(OUT_PART, HEAD_OUT, "\t__builtin_memcpy(d, (const void *)s, n); n = 0;\n"), RAN),
    ("no-barrier", everywhere(H, ('\t__asm__ volatile("" : : : "memory");', "")), None),
]

def fails(header):  # the FAIL lines of shared.sh with this header
    with tempfile.TemporaryDirectory(prefix="shared-defect.") as t:
        d = Path(t) / "src/desktop-integration/darlinghost"; d.mkdir(parents=True)
        for n in ("include", "tests"): shutil.copytree(D / n, d / n)
        (Path(t) / "src/startup").symlink_to(D.parents[1] / "startup"); (d / "include/dh_shared.h").write_text(header)
        (Path(t) / "run").mkdir()
        p = subprocess.run(["bash", str(d / "tests/shared.sh"), "--host", arch], capture_output=True, text=True, env={"PATH": "/usr/bin:/bin:/usr/sbin:/sbin", "TMPDIR": t, "SHARED_RUN": t + "/run"})
        if " cases, " not in p.stdout or p.stdout.startswith("n/a"): sys.exit("shared.sh did not run: " + p.stdout + p.stderr)
        return [l for l in p.stdout.splitlines() if l.startswith("FAIL")]

f = fails(H)
if f: sys.exit("the unchanged header is not green: " + f[0])
unknown = set(args) - {n for n, _, _ in DEFECTS}
if unknown: sys.exit("no such defect: " + " ".join(sorted(unknown)))
bad = 0
for name, header, want in DEFECTS:
    if args and name not in args: continue
    f = fails(header); good = any(want in l for l in f) if want else not f; bad += not good
    print(("red   " if f else "green ") + name + ("" if want else "  (expected: no test can see it)") + ("" if good else "  <-- NOT AS EXPECTED"), flush=True)
print(f"== {bad} not as expected"); sys.exit(bad != 0)

#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# x1_probe.sh SHIMDIR WORKDIR: fails if a BSD syscall wrapper of SHIMDIR/syscall_arch.h lets a value live in x1 across the svc (the kernel clobbers x1).
set -euo pipefail
SHIM="$1"; W="$2"
mkdir -p "$W"
cat > "$W/x1.c" <<EOC
#include "$SHIM/syscall_arch.h"
long f0(long fd, long b) { long r = __syscall0(5); return r + b + fd; }
long f1(long fd, long b) { long r = __syscall1(5, fd); return r + b; }
long f2(long fd, long b) { long r = __syscall2(5, fd, b); return r + b; }
long f3(long fd, long b, long c) { long r = __syscall3(5, fd, b, c); return r + b; }
long f4(long fd, long b, long c, long d) { long r = __syscall4(5, fd, b, c, d); return r ^ b ^ c; }
EOC
clang -target arm64-apple-macos11 -O2 -c "$W/x1.c" -o "$W/x1.o"
# after an svc, any read of x1 or w1 before a write to it is the bug (the later write is allowed to name x1 as its destination only)
objdump -d --no-show-raw-insn "$W/x1.o" | python3 -I -c '
import re, sys
bad = fn = seen = 0
for l in sys.stdin:
    if re.match(r"^[0-9a-f]+ <", l): fn = l.split("<")[1].split(">")[0]; seen = 0; continue
    t = l.split("\t")
    if len(t) < 2: continue
    op = t[1].strip(); args = t[2].split(";")[0].strip() if len(t) > 2 else ""
    if op == "svc": seen = 1; continue
    if not seen: continue
    ops = [a.strip() for a in args.split(",")]
    if re.search(r"\b[xw]1\b", args) and not (ops[0] in ("x1", "w1") and op in ("mov", "ldr", "add", "sub", "movz", "eor")):
        print("x1 read after svc in", fn, ":", op, args); bad = 1
    if ops[0] in ("x1", "w1") or op == "ret": seen = 0
sys.exit(bad)'
echo "x1 probe ok"

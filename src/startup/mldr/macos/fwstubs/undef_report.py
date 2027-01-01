#!/usr/bin/python3 -I
# SPDX-License-Identifier: GPL-3.0-only
# undef_report.py OBJDIR OUT: the undefined symbols of a set of objects (nm -u) minus what the objects define themselves, minus every export of every library in
# $FW_BASE/lib and $FW_BASE/root (re-exports followed, libSystem.tbd read). Writes OUT/undefined-all.txt (symbol, first object).
import glob, os, re, subprocess, sys
C = os.environ.get("FW_BASE") or sys.exit("undef_report.py: set FW_BASE to the folder with lib/ and root/")
objdir, out = sys.argv[1], sys.argv[2]
def run(*a):
    return subprocess.run(a, capture_output=True, text=True).stdout
undef, defined = {}, set()
objs = sorted(glob.glob(os.path.join(objdir, "*.o")))
for o in objs:
    for line in run("nm", "-arch", "arm64", o).split("\n"):
        m = re.match(r"[0-9a-f]{16}\s(\w)\s(\S+)$", line)
        if m:
            defined.add(m.group(2)); continue
        m = re.match(r"\s{16,17}U\s(\S+)$", line)
        if m:
            undef.setdefault(m.group(1), os.path.basename(o))
libs = []
for base in (C + "/lib", C + "/root"):
    for d, _, fs in os.walk(base):
        if ".prev-" in d:
            continue
        for f in fs:
            p = os.path.join(d, f)
            if not os.path.islink(p) and os.path.isfile(p) and not f.endswith((".txt", ".sh", ".py", ".tbd", ".names")) and "Mach-O" in run("file", p) and "shared library" in run("file", p):
                libs.append(p)
have = set()
tb = C + "/lib/libSystem.tbd"
if os.path.exists(tb):
    t = open(tb).read(); have |= set(re.findall(r"[A-Za-z0-9_$.]+", t[t.index("symbols:"):]))
for p in libs:
    have |= {x.split()[-1] for x in run("nm", "-arch", "arm64", "-gU", p).split("\n") if x.strip()}
    have |= {m.group(1) for m in re.finditer(r"^\s+\[re-export\] (\S+)", run("dyld_info", "-exports", p), re.M)}
rest = {s: o for s, o in undef.items() if s not in defined and s not in have}
os.makedirs(out, exist_ok=True)
open(out + "/undefined-all.txt", "w").write("".join("%s %s\n" % kv for kv in sorted(rest.items())))
print("%d objects, %d undefined, %d defined by themselves, %d libraries read, %d left" % (len(objs), len(undef), len(defined), len(libs), len(rest)))

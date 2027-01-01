#!/usr/bin/python3 -I
# SPDX-License-Identifier: GPL-3.0-only
# usage: check-loadpaths.py FOLDER   (FOLDER has lib/ and root/)
# Checks the libraries of FOLDER/lib (and root/) for dyld: (1) every load path exists as a file in root/ or as a library of lib/ with that
# base name; (2) every undefined symbol of a library is exported by the library it is bound to (two-level namespace), re-exports followed; libSystem is read
# from libSystem.tbd. Prints every gap, with who asks; exit 1 if there is one. One run shows them all.
import os, re, subprocess, sys
if len(sys.argv) != 2 or not os.path.isdir(sys.argv[1]):
    sys.exit("usage: check-loadpaths.py FOLDER   (FOLDER has lib/ and root/)")
L = os.path.abspath(sys.argv[1])
def run(*a):
    r = subprocess.run(a, capture_output=True, text=True); return r.stdout
def is_macho(p):
    out = run("file", p)
    return "Mach-O" in out and ("dynamically linked shared library" in out or "bundle" in out)
libs = []
for base in (L + "/lib", L + "/root"):
    for d, _, fs in os.walk(base):
        if ".prev-" in d: continue # an earlier build that was set aside
        for f in fs:
            p = os.path.join(d, f)
            if not os.path.islink(p) and os.path.isfile(p) and not f.endswith((".txt", ".sh", ".py", ".tbd")) and is_macho(p):
                libs.append(p)
def find_by_leaf(leaf):
    for p in libs:
        if os.path.basename(p) == leaf or os.path.basename(p) == leaf + ".dylib":
            return p
    return None
def find_by_path(ip):
    q = L + "/root" + ip
    if os.path.exists(q): return q
    return find_by_leaf(os.path.basename(ip))
def install_name(p):
    o = run("otool", "-D", p).split("\n"); return o[1].strip() if len(o) > 1 else ""
def loads(p):
    out, re_ = [], []
    cmd = None
    for line in run("otool", "-l", p).split("\n"):
        m = re.match(r"\s+cmd (LC_\w+)", line)
        if m: cmd = m.group(1)
        m = re.match(r"\s+name (\S+) \(offset", line)
        if m and cmd in ("LC_LOAD_DYLIB", "LC_LOAD_WEAK_DYLIB", "LC_REEXPORT_DYLIB", "LC_LOAD_UPWARD_DYLIB"):
            out.append(m.group(1))
            if cmd == "LC_REEXPORT_DYLIB": re_.append(m.group(1))
    return out, re_
def tbd_symbols(path):
    t = open(path).read(); t = t[t.index("symbols:"):]
    return set(re.findall(r"[A-Za-z0-9_$.]+", t[len("symbols:"):]))
_cache = {}
def exports(p, seen=()):
    if p in _cache: return _cache[p]
    s = set(x.split()[-1] for x in run("nm", "-arch", "arm64", "-gU", p).split("\n") if x.strip())
    # a symbol re-exported one by one (NSObject in CoreFoundation) is not in nm's list, only in the export trie
    s |= set(m.group(1) for m in re.finditer(r"^\s+\[re-export\] (\S+)", run("dyld_info", "-exports", p), re.M))
    for rp in loads(p)[1]:
        q = find_by_path(rp)
        if q and q not in seen: s |= exports(q, seen + (p,))
    _cache[p] = s; return s
gaps = 0
# one place per library (arch): frameworks in lib/, libraries of /usr/lib in root/usr/lib; a guest runs in a fresh root of its own
for p in sorted(libs):
    r = os.path.relpath(p, L)
    if r.startswith("root/System/"): print("NOTE wrong place, frameworks belong in lib/: %s" % r)
    elif r.startswith("lib/") and install_name(p).startswith("/usr/lib/"): print("NOTE wrong place, belongs in root%s: %s" % (install_name(p), r))
nolib, undef = {}, {}
if not os.path.isfile(L + "/lib/libSystem.tbd"):
    sys.exit("no %s/lib/libSystem.tbd: the names wanted from libSystem cannot be checked" % L)
libsys = tbd_symbols(L + "/lib/libSystem.tbd")
in_lib = {os.path.basename(p): p for p in libs if p.startswith(L + "/lib/")}
for p in sorted(libs):
    me = os.path.relpath(p, L)
    first = in_lib.get(os.path.basename(p))
    if first and first != p and p.startswith(L + "/root/"): # a copy in root/ of a library of lib/: checked there; say only when it is not the same build
        if open(first, "rb").read() != open(p, "rb").read(): print("NOTE other build than in lib/: %s" % me)
        continue
    mine = install_name(p)
    # nm names a library by its file name up to the first dot (libobjc for libobjc.A.dylib): look it up through this library's own load paths
    short = {os.path.basename(x).split(".")[0]: x for x in loads(p)[0]}
    for lp in loads(p)[0]:
        if lp == mine or lp.startswith("@") or lp == "/usr/lib/libSystem.B.dylib": continue
        if not find_by_path(lp):
            print("MISSING FILE %s   wanted by %s" % (lp, me)); gaps += 1
    for line in run("nm", "-arch", "arm64", "-m", "-u", p).split("\n"):
        m = re.match(r"\s+\(undefined\) (?:weak )?external (\S+) \(from (\S+)\)", line)
        if not m: continue
        sym, frm = m.groups()
        if frm in ("libSystem", "libSystem.B"):
            ok = sym in libsys
        else:
            q = (find_by_path(short[frm]) if frm in short else None) or find_by_leaf(frm)
            if not q:
                nolib.setdefault((frm, me), []).append(sym); continue
            ok = sym in exports(q)
        if not ok:
            undef.setdefault((frm, me), []).append(sym)
for (frm, me), syms in sorted(nolib.items()):
    print("NO LIBRARY %s   %d symbols wanted by %s, e.g. %s" % (frm, len(syms), me, " ".join(syms[:4]))); gaps += 1
for (frm, me), syms in sorted(undef.items()):
    print("UNDEFINED in %s   %d symbols wanted by %s: %s" % (frm, len(syms), me, " ".join(syms[:12]))); gaps += len(syms)
print("%d gap(s)" % gaps)
sys.exit(1 if gaps else 0)

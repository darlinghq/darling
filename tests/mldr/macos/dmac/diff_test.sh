#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Self-test of diff.sh without an engine: a stub dmac execs the guest, and shell scripts stand in for guest and host
# build. Each case must end ok, or FAIL with its reason; then mutated copies of diff.sh and difftree.py must each make
# a case end differently. Env: OUT; DMAC_TEST_JOBS caps the mutations run at once (default: the CPU count, at most 8);
# DMAC_TEST_CASE=NAME runs that one self-test case (a name from the list below, "only b" included) and nothing else.
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
unset D_ONLY REQUIRE
REPO="$(cd "$HERE/../../../.." && pwd)"
T="${OUT:-$REPO/build-macos/dmac}/diff_test.$(date +%Y%m%d-%H%M%S).$$" # a folder of its own each run: an earlier run's is never wiped; this one is removed at the end when all is ok
. "$HERE/wipe.sh"; wipe() { wipe_dir "$1"; } # also dirs without permissions and flagged files (uchg)
wipe "$T" || exit 2; mkdir -p "$T/bin" && T="$(cd "$T" && pwd -P)" || exit 2

# dmac run --engines E PROG ARG... goes to a stand-in engine that prints a banner and runs the guest
printf '#!/bin/sh\nshift 3; exec "%s/bin/eng" "$@"\n' "$T" > "$T/bin/dmac"; chmod +x "$T/bin/dmac"
# prog NAME BODY: a /bin/sh program; $1 is the work dir when the case passes @W@
prog() { printf '#!/bin/sh\n%s\n' "$2" > "$T/bin/$1"; chmod +x "$T/bin/$1"; }
prog ref 'echo hello; printf abc > "$1/out.txt"; ln -s out.txt "$1/l"; exit 0'
prog same 'echo hello; printf abc > "$1/out.txt"; ln -s out.txt "$1/l"; exit 0'
prog bytes 'echo hello; printf abd > "$1/out.txt"; ln -s out.txt "$1/l"; exit 0'
prog mode 'echo hello; printf abc > "$1/out.txt"; chmod 600 "$1/out.txt"; ln -s out.txt "$1/l"; exit 0'
prog link 'echo hello; printf abc > "$1/out.txt"; ln -s other "$1/l"; exit 0'
prog extra 'echo hello; printf abc > "$1/out.txt"; ln -s out.txt "$1/l"; : > "$1/stray"; exit 0'
prog status 'echo hello; printf abc > "$1/out.txt"; ln -s out.txt "$1/l"; exit 3'
prog stdout 'echo hellO; printf abc > "$1/out.txt"; ln -s out.txt "$1/l"; exit 0'
prog fault 'echo hello; echo "fex_host: guest ran too long (alarm)" >&2; exit 70'
prog signal 'echo hello; kill -SEGV $$'
prog own70 'echo hello; exit 70'
prog failline 'echo "check x: FAIL"; exit 0'
prog arg 'echo "dir $1"; exit 0'
prog eng 'echo "fex_host: host arch=test" >&2; exec "$@"'
prog eng2 'echo "fex_host: host arch=other" >&2; exec "$@"'
prog engfail 'echo "fex_host: host arch=test" >&2; exit 5'
prog engfault 'echo "fex_host: host arch=test" >&2; echo "fex_host: guest ran too long (alarm)" >&2; exit 70'
prog home 'echo "home=$HOME"'
prog cat 'cat'
prog quiet 'exit 0'
prog errx 'echo hello; echo x >&2'
prog erry 'echo hello; echo y >&2'
prog dot 'echo hello; printf abc > "$1/out.txt"; ln -s out.txt "$1/l"; : > "$1/.hidden"; exit 0'
prog unr_ref 'echo hello; mkdir "$1/x"; : > "$1/x/f"; chmod 000 "$1/x/f"'
prog unr_more 'echo hello; mkdir "$1/x"; printf abc > "$1/x/f"; chmod 000 "$1/x/f"'
prog unrdir 'echo hello; mkdir "$1/x"; chmod 000 "$1/x"'
printf 'stdin-text\n' > "$T/stdin.txt"
# guests for the metadata checks: the base program (as ref/same), then one extra step each; $T is expanded here
B='echo hello; printf abc > "$1/out.txt"; ln -s out.txt "$1/l"'
prog hl "$B; ln \"\$1/out.txt\" \"\$1/h\"; exit 0"
prog hlcopy "$B; cp \"\$1/out.txt\" \"\$1/h\"; exit 0"
prog hlout "$B; ln -f \"\$1/out.txt\" \"\$1/../outlink\"; exit 0"
prog xa "$B; xattr -w user.k v \"\$1/out.txt\"; exit 0"
prog xaval "$B; xattr -w user.k w \"\$1/out.txt\"; exit 0"
prog xaname "$B; xattr -w user.j v \"\$1/out.txt\"; exit 0"
prog xdir "$B; mkdir \"\$1/d\"; xattr -w user.k v \"\$1/d\"; exit 0"
prog nodir "$B; mkdir \"\$1/d\"; exit 0"
prog xlink "$B; xattr -s -w user.k v \"\$1/l\"; exit 0"
prog fhid "$B; chflags hidden \"\$1/out.txt\"; exit 0"
prog fdump "$B; chflags nodump \"\$1/out.txt\"; exit 0"
prog fuchg "$B; chflags uchg \"\$1/out.txt\"; exit 0"
prog fappnd "$B; chflags uappnd \"\$1/out.txt\"; exit 0"
prog fopq "$B; mkdir \"\$1/d\"; chflags opaque \"\$1/d\"; exit 0"
prog rdonly 'echo hello; cat "$1/f" > /dev/null'
printf '#!/usr/bin/perl\n@s = stat($ARGV[0]); open F, ">", $ARGV[0]; print F "new"; close F; utime($s[8], $s[9], $ARGV[0]);\n' > "$T/bin/rewrite"
printf '#!/usr/bin/perl\n@s = stat($ARGV[0]); open F, ">", $ARGV[1]; close F; utime($s[8], $s[9], $ARGV[1]);\n' > "$T/bin/copytime"; chmod +x "$T/bin/rewrite" "$T/bin/copytime"
prog rrest 'echo hello; "$(dirname "$0")/rewrite" "$1/f"'
prog rlost 'echo hello; printf new > "$1/f"'
prog rdir 'echo hello; : > "$1/d/x"'
mkdir -p "$T/fx/d"; printf old > "$T/fx/f"; TZ=UTC touch -t 200101010101 "$T/fx/f" # a fixture file dated 2001 (in UTC, the guests' zone), and a directory
prog hlo444 "$B; ln \"\$1/../out444\" \"\$1/h\"; exit 0"
prog tcpa 'echo hello; cp -p "$1/a" "$1/g"'
prog tcpb 'echo hello; cp -p "$1/b" "$1/g"'
prog tmv 'echo hello; mv "$1/a" "$1/g"'
prog tsec 'echo hello; "$(dirname "$0")/copytime" "$1/a" "$1/g"'
mkdir -p "$T/fx2"; printf x > "$T/fx2/a"; printf x > "$T/fx2/b" # fresh files: only the fixed times of the fixture copy tell them apart
prog tsecb 'echo hello; "$(dirname "$0")/copytime" "$1/b" "$1/g"'
prog mt1 "$B; touch -t 200101010101 \"\$1/out.txt\"; exit 0"
prog mt2 "$B; touch -t 200202020202 \"\$1/out.txt\"; exit 0"
# 64 MiB: APFS keeps a hole in a file only from about that size on (a smaller truncated file reads as all data)
SP='echo hello; truncate -s 67108864 "$1/a"; printf Z | dd of="$1/a" bs=1 seek=%s conv=notrunc 2> /dev/null'
prog sp "$(printf "$SP" 33554432)"
prog spmove "$(printf "$SP" 33554433)"
prog spblock "$(printf "$SP" 34603008)"
prog spsize "$(printf "$SP" 33554432); truncate -s 67108865 \"\$1/a\""
# the same content with two 1 MiB blocks of written zeros, so 2 MiB on disk instead of 64: the hole and the zeros must compare equal
prog spdense "$(printf "$SP" 33554432); dd if=/dev/zero of=\"\$1/a\" bs=1048576 count=2 conv=notrunc 2> /dev/null"

# selftest DIR RUN: runs every case with DIR's diff.sh in the work dir RUN; prints one line per case, "name: ok" or "name: FAIL <reason prefix>"
sel() { [ -z "${DMAC_TEST_CASE:-}" ] || [ "$DMAC_TEST_CASE" = "$1" ]; } # is self-test case NAME to run?
# direct checks of difftree.py functions (a heredoc inside $( ) is not portable to the bash 3.2 of macOS): they print one line
cat > "$T/window.py" <<'PY'
import sys; sys.path.insert(0, sys.argv[1]); import difftree as d
S, E, s = 10**18, 10**18 + 10**10, 10**9  # start and end of a run, and a second, in ns: no clock is read
f = lambda m, b=None: "yes" if d.set_explicitly(m, b, S, E) else "no"
print("start-3s", f(S - 3 * s), "start-9s", f(S - 9 * s), "end+3s", f(E + 3 * s), "end+9s", f(E + 9 * s), "inside", f(S + s), "unchanged", f(S - 9 * s, S - 9 * s))
PY
cat > "$T/clean.py" <<'PY'
import os, shutil, subprocess, sys; sys.path.insert(0, sys.argv[1]); import difftree as d
r = sys.argv[2]; P = lambda *a: r.rstrip("/") + "/" + "/".join(a)
def mk(n, body=b"", mode=0o644, flags=0):
    with open(P(n), "wb") as fh: fh.write(body)
    os.chmod(P(n), mode)
    if flags: os.chflags(P(n), flags)
def state(*names):  # mode, flags, times, size of what must not change
    return [(lambda s: (s.st_mode, s.st_flags, s.st_mtime_ns, s.st_size))(os.lstat(P(n))) for n in names]
res = []
for n in ("out", "tree", "tree/d", "tree2", "o5", "o6", "tree5", "tree6", "decoy"): os.makedirs(P(n))
# 1 a hard link to a file outside keeps the flags of the outside name; a flagged link is left and said so; the rest is cleared
for n in ("out/x", "out/z", "tree/f", "tree/d/h"): mk(n)
os.link(P("out/x"), P("tree/y")); os.symlink("../out/z", P("tree/s"))
for n in ("out/x", "out/z", "tree/f", "tree/d/h"): os.chflags(P(n), 2)  # uchg; tree/y is another name of out/x
os.chflags(P("tree/s"), 2, follow_symlinks=False)  # the link itself is flagged, its target out/z must stay so
os.chflags(P("tree/d"), 4)  # uappnd
os.makedirs(P("tree/d2")); mk("tree/d2/q"); os.chmod(P("tree/d2"), 0); mk("tree/n", b"", 0o644, 0x8001 | 2)  # nodump, hidden and uchg
nbad = d.clean(P("tree"))
flag = lambda n: os.lstat(P(n)).st_flags
res.append("hardlinked_kept" if flag("out/x") else "hardlinked_cleared")
res.append("symlink_target_kept" if flag("out/z") else "symlink_target_cleared")
res.append("tree_cleared" if os.lstat(P("tree/d2")).st_mode & 0o700 == 0o700 and not (flag("tree/f") or flag("tree/d") or flag("tree/d/h") or flag("tree/s")) else "tree_flagged")
res.append("outside_link_reported" if nbad == 1 else "reported_%d" % nbad)
res.append("other_flags_kept" if flag("tree/n") == 0x8001 else "other_flags_%x" % flag("tree/n"))
for n in ("out/x", "out/z"): os.chflags(P(n), 0)
# 2 a file outside, mode 444, hard linked into the tree: its mode, flags and content stay, and the link can be removed
mk("out/w", b"keep", 0o444); os.makedirs(P("tree2/sub")); os.link(P("out/w"), P("tree2/sub/w2")); os.chmod(P("tree2/sub"), 0)
before = state("out/w"); d.clean(P("tree2")); shutil.rmtree(P("tree2"))
res.append("outside_file_kept" if state("out/w") == before and open(P("out/w"), "rb").read() == b"keep" else "outside_file_changed")
# 3 a symlink as the root, in every spelling: refused (status 2) and nothing outside changes
os.chmod(P("out"), 0o500); os.symlink("out", P("lnk")); before = state("out", "out/w")
rcs = [subprocess.run([sys.executable, "-I", "-B", sys.argv[1] + "/difftree.py", "--clean", P(x)], capture_output=True).returncode
       for x in ("lnk", "lnk/", "lnk//", "lnk/.", "tree/..")]
res.append("root_refused" if rcs == [2] * 5 and state("out", "out/w") == before else "root_%s" % rcs)
os.chmod(P("out"), 0o700)
# 4 a directory swapped for a link, or for another directory, after the scan and before the open: not entered, nothing outside changes
def swap(n, o, tree, with_link):
    os.makedirs(P(tree, "sub")); mk(tree + "/sub/a"); mk(o + "/keep", b"k", 0o600, 4); os.chmod(P(o), 0o500 if with_link else 0o700)  # a directory with 500 cannot be moved
    if not with_link: os.makedirs(P(o, "inner")); os.chmod(P(o, "inner"), 0)  # cleaned (mode 700) only if the decoy is entered
    def hook(fd, name):
        if name != "sub": return
        os.rename(name, "old", src_dir_fd=fd, dst_dir_fd=fd)
        if with_link: os.symlink(P(o), name, dir_fd=fd)
        else: os.rename(P(o), P(tree, "sub"))
    d.HOOK = hook; bad = d.clean(P(tree)); d.HOOK = None
    k = os.lstat(P(o) if with_link else P(tree, "sub"))  # the outside directory, or the decoy now named sub
    return bad, k
before = None
bad, k = swap("s5", "o5", "tree5", True)
res.append("swap_link_kept" if bad >= 1 and k.st_mode & 0o777 == 0o500 and flag("o5/keep") == 4 else "swap_link_followed")
bad, k = swap("s6", "o6", "tree6", False)
res.append("swap_dir_not_entered" if bad >= 1 and os.lstat(P("tree6/sub/keep")).st_flags == 4 and os.lstat(P("tree6/sub/inner")).st_mode & 0o777 == 0 else "swap_dir_entered")
os.chmod(P("o5"), 0o700); os.chmod(P("tree6/sub/inner"), 0o700)
for n in ("o5/keep", "tree6/sub/keep"): os.chflags(P(n), 0)
print(*res)
PY
cat > "$T/clean2.py" <<'PY'
import getpass, os, subprocess, sys; sys.path.insert(0, sys.argv[1]); import difftree as d
r = sys.argv[2]; P = lambda *a: r.rstrip("/") + "/" + "/".join(a)
def mk(n, flags=0, mode=0o644):
    with open(P(n), "wb") as fh: fh.write(b"x")
    os.chmod(P(n), mode)
    if flags: os.chflags(P(n), flags)
res = []
# 1 another device, made by a hook (nothing is mounted): refused with status 2 before any mode changes, and again when met late
for n in ["dev/a/mnt", "dev2/a/mnt"] + ["dev/b%d" % i for i in range(8)]: os.makedirs(P(n))
for n in ["dev2/a"] + ["dev/b%d" % i for i in range(8)]: os.chmod(P(n), 0)
os.chmod(P("dev2/a"), 0o700); ino2 = os.lstat(P("dev2/a/mnt")).st_ino; os.chmod(P("dev2/a"), 0)
ino = os.lstat(P("dev/a/mnt")).st_ino
d.DEV_HOOK = lambda st: st.st_dev + 1 if st.st_ino == ino else st.st_dev
rc = d.clean_status(P("dev"))
res.append("device_refused" if rc == 2 and all(os.lstat(P("dev/b%d" % i)).st_mode & 0o777 == 0 for i in range(8)) else "device_%d" % rc)
d.DEV_HOOK = lambda st: st.st_dev + 1 if st.st_ino == ino2 else st.st_dev
rc = d.clean_status(P("dev2"))
res.append("device_late_refused" if rc == 2 else "device_late_%d" % rc)
d.DEV_HOOK = None
# 2 an entry that cannot be opened (an ACL denying its owner) is reported, and the entries before and after it are cleaned
for n in ("err/0first", "err/acl", "err/zlast"): os.makedirs(P(n))
for n in ("err/0first", "err/zlast"): mk(n + "/f", 2); os.chmod(P(n), 0)
subprocess.run(["chmod", "+a", getpass.getuser() + " deny list,search,readattr", P("err/acl")], check=True)
try: bad = d.clean(P("err"))
finally: subprocess.run(["chmod", "-N", P("err/acl")], check=True)  # also when the clean dies
ok = all(os.lstat(P(n)).st_mode & 0o700 == 0o700 and os.lstat(P(n + "/f")).st_flags == 0 for n in ("err/0first", "err/zlast"))
res.append("acl_reported_rest_cleaned" if bad == 1 and ok else "acl_%d_%s" % (bad, ok))
# 3 names with a newline
os.makedirs(P("nl/c\nd")); mk("nl/c\nd/a\nb", 2); mk("nl/e\nf", 4); os.chmod(P("nl/c\nd"), 0)
bad = d.clean(P("nl"))
res.append("newline_cleaned" if bad == 0 and os.lstat(P("nl/c\nd/a\nb")).st_flags == 0 and os.lstat(P("nl/e\nf")).st_flags == 0 else "newline_%d" % bad)
# 4 a mode-000 file with uappnd or uchg, which cannot be opened: its flags are cleared by name, its mode stays
os.makedirs(P("m0")); mk("m0/a", 4, 0); mk("m0/c", 2, 0)
bad = d.clean(P("m0"))
res.append("mode000_flags_cleared" if bad == 0 and all(os.lstat(P("m0", n)).st_flags == 0 and os.lstat(P("m0", n)).st_mode & 0o777 == 0 for n in "ac") else "mode000_%d" % bad)
# 5 an unreadable directory swapped, after the scan, for another unreadable directory outside: the other one keeps its mode
for n in ("sw/sub", "decoy"): os.makedirs(P(n)); os.chmod(P(n), 0o200)
def hook(fd, name):
    if name == "sub":
        os.rename(name, "old", src_dir_fd=fd, dst_dir_fd=fd); os.rename(P("decoy"), P("sw/sub"))
d.HOOK = hook; bad = d.clean(P("sw")); d.HOOK = None
res.append("swapped_mode_kept" if bad >= 1 and os.lstat(P("sw/sub")).st_mode & 0o777 == 0o200 else "swapped_mode_%o" % (os.lstat(P("sw/sub")).st_mode & 0o777))
# 6 a root without read permission (mode 000 or 300) is repaired before the search, and is cleaned; a mount below it still refuses
for n, m in (("r0", 0), ("r3", 0o300)):
    os.makedirs(P(n, "x")); os.chmod(P(n), m)
    bad = d.clean(P(n)); os.chmod(P(n), 0o700) if bad else None
    res.append("root%03o_cleaned" % m if bad == 0 and os.lstat(P(n)).st_mode & 0o777 == 0o700 else "root%03o_%d" % (m, bad))
os.makedirs(P("r0m/mnt")); rino = os.lstat(P("r0m/mnt")).st_ino; os.chmod(P("r0m"), 0)
d.DEV_HOOK = lambda st: st.st_dev + 1 if st.st_ino == rino else st.st_dev
rc = d.clean_status(P("r0m")); d.DEV_HOOK = None
res.append("root_mount_refused" if rc == 2 else "root_mount_%d" % rc)
# 7 an unreadable directory with uchg (the chmod is refused while it is set): flags cleared by name, then the mode
os.makedirs(P("uc/sub")); mk("uc/sub/f"); os.chmod(P("uc/sub"), 0); os.chflags(P("uc/sub"), 2)
bad = d.clean(P("uc"))
res.append("unreadable_uchg_cleaned" if bad == 0 and os.lstat(P("uc/sub")).st_flags == 0 and os.lstat(P("uc/sub")).st_mode & 0o700 == 0o700 else "unreadable_uchg_%d" % bad)
print(*res)
PY
cat > "$T/times.py" <<'PY'
import sys; sys.path.insert(0, sys.argv[1]); import difftree as d
S, E, s = 10**18, 10**18 + 10**10, 10**9; F = S - 100 * s  # a fixture time far before the run; no clock is read
f = lambda m, b=None, dr=False: d.time_row(m, b, dr, S, E) or "-"
print("unchanged", f(F, F), "copied", f(F - s), "explicit", f(S - 50 * s), "written", f(S + s), "changed", f(S + s, F),
      "dir_written", f(S + s, F, True), "dir_explicit", f(S - 50 * s, F, True) != "-")
PY
cat > "$T/age.py" <<'PY'
import os, sys; sys.path.insert(0, sys.argv[1]); import difftree as d
r = sys.argv[2]; P = lambda *a: "/".join((r,) + a)
def tree(n):  # the same tree, made at different moments
    os.makedirs(P(n, "d/e")); os.makedirs(P(n, "z"))
    for f in ("a", "d/b", "d/e/c"): open(P(n, f), "w").close()
    os.symlink("a", P(n, "l"))
for n in ("t1", "t2"): tree(n); d.age(P(n))
rows = lambda n: [(rel, st.st_mtime_ns) for p, rel, st in sorted(d.walk(P(n)), key=lambda e: e[1])]
a, b = rows("t1"), rows("t2")
print("same" if a == b else "differ", "distinct" if len({t for _, t in a}) == len(a) else "equal", "frac" if all(t % 10**9 != 0 and t % 1000 != 0 for _, t in a) else "whole",
      "old" if all(t < 11 * 10**17 and t >= d.AGE_BASE * 10**9 for _, t in a) else "young")
PY
cat > "$T/seek.py" <<'PY'
import errno, os, sys; sys.path.insert(0, sys.argv[1]); import difftree as d
GiB = 2**30
calls = []; real_pread, real_lseek = os.pread, os.lseek
os.pread = lambda *a: (calls.append(1), real_pread(*a))[1]
def digest(p, size):
    del calls[:]; fd = os.open(p, os.O_RDONLY)
    try: return d.content_digest(fd, size), len(calls)
    finally: os.close(fd)
def sparse(p, size, at):
    with open(p, "wb") as fh: fh.truncate(size); fh.seek(at); fh.write(b"x")
out = []
big = sys.argv[2] + "/big"; sparse(big, 4 * GiB + 10, 4 * GiB + 5)  # a hole of 4 GiB, read as one block of data
out.append("holes_skipped" if digest(big, 4 * GiB + 10)[1] <= 4 else "holes_read")
os.unlink(big)
mid = sys.argv[2] + "/mid"; sparse(mid, 72 << 20, 40000000)
want, n = digest(mid, 72 << 20)
def no_holes(*a): raise OSError(errno.EINVAL, "no SEEK_DATA")
os.lseek = no_holes
got, m = digest(mid, 72 << 20)
out.append("dense_same" if got == want else "dense_differs"); out.append("dense_reads_all" if m >= 72 else "dense_skips")
print(*out)
PY
selftest() (
	D_OUT="$2"; wipe "$D_OUT" || exit 2; mkdir -p "$D_OUT"; D_OUT="$(cd "$D_OUT" && pwd -P)"
	DMAC="$T/bin/dmac"; ENGINES=/unused
	. "$1/diff.sh"
	c() { # NAME STATUS REF GUEST
		sel "$1" || { dreset; return; }
		local out; D_STATUS="$2"; [ "$3" = - ] || D_REF="$T/bin/$3"; out="$(dcase "$1" "$T/bin/$4" @W@ 2>&1 | head -1)"; dreset # dcase ran in the subshell
		case "$out" in "ok: $1 "*) echo "$1: ok";; "FAIL: $1: "*) echo "$1: FAIL $(echo "${out#FAIL: $1: }" | cut -d' ' -f1-3)";; *) echo "$1: ? $out";; esac
	}
	c same 0 ref same; c bytes 0 ref bytes; c mode 0 ref mode; c link 0 ref link; c extra 0 ref extra
	c status 0 ref status; c stdout 0 ref stdout; c fault 0 ref fault; c signal 0 ref signal
	c own70 70 own70 own70; c failline 0 failline failline; c arg 0 arg arg
	c dot 0 ref dot; c unreadable 0 unr_ref unr_more; c unreadable_dir 0 unrdir unrdir; c quiet 0 quiet quiet
	D_FIXTURE=/nonexistent; c nofixture 0 ref same
	dliteral hello; c literal 0 - same
	dliteral hellx; c literal_bad 0 - same
	D_MUST='^nomatch'; c must_bad 0 ref same
	D_STDIN="$T/stdin.txt"; D_MUST='^stdin-text$'; c stdin 0 cat cat
	dliteral home=; c env 0 - home
	D_DIRECT=("$T/bin/eng"); c direct 0 ref same
	D_DIRECT=("$T/bin/eng2"); c direct_banner 0 ref same
	D_DIRECT=("$T/bin/engfail"); c direct_status 0 ref same
	D_DIRECT=("$T/bin/engfault"); c direct_fault 0 ref same
	D_STDERR=all; c stderr_all 0 errx erry
	c hl_same 0 hl hl; c hl_copy 0 hl hlcopy; c hl_outside 0 ref hlout; c hl_outside_same 0 hlout hlout
	c xattr_same 0 xa xa; c xattr_value 0 xa xaval; c xattr_name 0 xa xaname; c xattr_missing 0 xa same
	c xattr_dir 0 xdir nodir; c xattr_link 0 xlink same
	c flags_same 0 fhid fhid; c flags_hidden 0 fhid same; c flags_nodump 0 fdump same
	printf x > "$D_OUT/out444"; chmod 444 "$D_OUT/out444" # a file outside the work dir that a guest links into it
	c wipe_outside 0 hlo444 hlo444
	sel outside_444 && echo "outside_444: $(stat -f %Lp "$D_OUT/out444") $(cat "$D_OUT/out444")"
	c flags_uchg_same 0 fuchg fuchg; c flags_uchg_missing 0 fuchg same; c flags_after_uchg 0 ref same
	c flags_uappnd_same 0 fappnd fappnd; c flags_uappnd_missing 0 fappnd same
	c flags_opaque_same 0 fopq fopq; c flags_opaque_missing 0 fopq nodir
	D_FIXTURE="$T/fx"; c changed_read 0 rdonly rdonly; D_FIXTURE="$T/fx"; c changed_restored 0 rrest rrest
	D_FIXTURE="$T/fx"; c changed_lost 0 rrest rlost; D_FIXTURE="$T/fx"; c changed_written 0 rlost rlost; D_FIXTURE="$T/fx"; c changed_dir 0 rdir rdir
	c mtime_same 0 mt1 mt1; c mtime_value 0 mt1 mt2; c mtime_set 0 mt1 same
	D_FIXTURE="$T/fx2"; c time_cp_same 0 tcpa tcpa; D_FIXTURE="$T/fx2"; c time_cp_other 0 tcpa tcpb; D_FIXTURE="$T/fx2"; c time_mv_same 0 tmv tmv
	D_FIXTURE="$T/fx2"; c time_secs_same 0 tsec tsec; D_FIXTURE="$T/fx2"; c time_secs_other 0 tsec tsecb
	D_FIXTURE="$T/fx2"; c time_secs_lost 0 tcpa tsec
	c sparse_same 0 sp sp; c sparse_dense 0 sp spdense; c sparse_moved 0 sp spmove; c sparse_block 0 sp spblock; c sparse_size 0 sp spsize
	# fixture files the run did not touch have no mtime line, however old; one it touched does
	local f="$2.ft"; mkdir -p "$f"; : > "$f/old"; touch -t 200101010101 "$f/old"; : > "$f/changed"
	python3 -I "$1/difftree.py" --snapshot "$f" > "$f.snap"; touch -t 200001010000 "$f/changed"
	# the attribute macOS adds to every file is not listed, whatever its value
	: > "$f/prov"; xattr -w com.apple.provenance x "$f/prov" 2> /dev/null
	sel system_xattrs && echo "system_xattrs: $(python3 -I "$1/difftree.py" "$f" | grep -c 'xattr')"
	sel fixture_times && echo "fixture_times: $(python3 -I "$1/difftree.py" "$f" "$f.snap" | awk -F'\t' '$2 == "mtime" { print $1 }' | tr '\n' ' ' | sed 's/ $//')"
	# the 5 s window, on both ends, from fixed start and end values (nothing depends on the load); SEEK_DATA and the dense fallback
	sel recursive_chmod && echo "recursive_chmod: $(grep -rlE 'chmod -R|chflags -R|chown -R' "$HERE" | grep -vc '/diff_test.sh$')"
	local w="$f/wipe"; wipe "$w"; mkdir -p "$w/o" "$w/d/sub"; printf keep > "$w/o/w"; chmod 444 "$w/o/w"; ln "$w/o/w" "$w/d/sub/w2"; chmod 000 "$w/d/sub"; ln -s o "$w/lnk"
	wipe_dir "$w/lnk/" 2> /dev/null; local r1=$?; wipe_dir "$w/d" 2> /dev/null; local r2=$?
	sel wipe && echo "wipe: $([ $r1 = 1 ] && [ -L "$w/lnk" ] && echo link_refused || echo link_removed) $([ $r2 = 0 ] && [ ! -e "$w/d" ] && echo dir_removed || echo dir_left) $([ "$(stat -f %Lp "$w/o/w")" = 444 ] && [ "$(cat "$w/o/w")" = keep ] && echo outside_kept || echo outside_changed)"
	wipe "$f/clean"; sel clean && echo "clean: $(python3 -I -B "$T/clean.py" "$1" "$f/clean" 2> /dev/null)"
	sel clean2 && echo "clean2: $(python3 -I -B "$T/clean2.py" "$1" "$f/clean2" 2> /dev/null)"
	# wipe_dir goes on after the clean's statuses 0 and 3 only (a stub clean gives the status), follows no link whose slash is
	# stripped, and returns the error of an rm that does not know -x
	local ws="$f/wstub" k; wipe "$ws" || exit 2; mkdir -p "$ws/fake"; cp "$1/wipe.sh" "$ws/"
	printf 'import os, sys\nsys.exit(int(os.environ["STUB_RC"]))\n' > "$ws/difftree.py"
	printf '#!/bin/sh\necho "$@" > "%s/rm.args"\nexit 4\n' "$ws" > "$ws/fake/rm"; chmod +x "$ws/fake/rm"
	local wr=""; for k in 0 1 2 3 5; do mkdir -p "$ws/t$k/x"; (. "$ws/wipe.sh"; STUB_RC=$k wipe_dir "$ws/t$k" 2> /dev/null); wr="$wr $k:$([ -e "$ws/t$k" ] && echo kept || echo gone)"; done
	mkdir -p "$ws/tgt"; : > "$ws/tgt/keep"; ln -s tgt "$ws/lnk"; (. "$ws/wipe.sh"; STUB_RC=0 wipe_dir "$ws/lnk//")
	mkdir -p "$ws/t6"; (. "$ws/wipe.sh"; PATH="$ws/fake:$PATH"; STUB_RC=0 wipe_dir "$ws/t6//"); local rr=$?
	local g="$f/guard" gr=""; wipe "$g" || exit 2; mkdir -p "$g/empty" "$g/marked" "$g/file" "$g/m300" "$g/m000"; : > "$g/marked/.m"; : > "$g/file/x"; : > "$g/m300/x"; : > "$g/m000/x"; chmod 300 "$g/m300"; chmod 000 "$g/m000"
	for k in nothere empty marked file m300 m000; do (. "$ws/wipe.sh"; wipe_guard "$g/$k" .m); gr="$gr $k:$?"; done; chmod 700 "$g/m300" "$g/m000"
	sel guard && echo "guard:$gr"
	sel ppc_override && echo "ppc_override: $(PPC=/guest ENGINES=/E bash -c ". '$1/paths.sh'; bash -c '. \"$1/paths.sh\"; echo \$PPCG \$PPC_ENGINE'; echo \$PPC" | tr '\n' ' ' | sed 's/ $//')"
	sel wipe2 && echo "wipe2:$wr $([ ! -e "$ws/lnk" ] && [ -e "$ws/tgt/keep" ] && echo slash_link_only || echo slash_link_followed) $([ $rr != 0 ] && [ "$(cat "$ws/rm.args" 2> /dev/null)" = "-rf -x -- $ws/t6" ] && echo rm_x_failed_returns || echo rm_x_$rr)"
	sel disk && echo "disk: $(. "$1/wipe.sh"; MINKB=1 low_disk "$f" && echo low || echo ok) $(. "$1/wipe.sh"; MINKB=999999999999 low_disk "$f" && echo low || echo ok)"
	sel age && echo "age: $(python3 -I -B "$T/age.py" "$1" "$f/age")"
	sel times && echo "times: $(python3 -I -B "$T/times.py" "$1")"
	sel window && echo "window: $(python3 -I -B "$T/window.py" "$1")"
	sel seek_data && echo "seek_data: $(python3 -I -B "$T/seek.py" "$1" "$f")"
	only() { # NAME: cases a and b with D_ONLY=NAME, then the totals
		sel "only $1" || return; local n; D_ONLY="$1"; echo "only $1: $({ for n in a b; do D_STATUS=0; dliteral hello; dcase "$n" "$T/bin/same" @W@; done; dsummary; echo "rc=$?"; } 2>&1 | sed 's/ (m + .*//' | tr '\n' ';')"
	}
	only b; only c
)
WANT='same: ok
bytes: FAIL files left by
mode: FAIL files left by
link: FAIL files left by
extra: FAIL files left by
status: FAIL want status 0,
stdout: FAIL stdout of m
fault: FAIL engine fault: m
signal: FAIL engine fault: m
own70: ok
failline: FAIL the program reports
arg: ok
dot: FAIL files left by
unreadable: FAIL files left by
unreadable_dir: FAIL difftree.py failed: PermissionError:
quiet: FAIL no stdout
nofixture: FAIL cannot set up
literal: ok
literal_bad: FAIL stdout is not
must_bad: FAIL stdout lacks /^nomatch/
stdin: ok
env: ok
direct: ok
direct_banner: FAIL banner '"'"'fex_host: host
direct_status: FAIL want status 0,
direct_fault: FAIL engine fault: d
stderr_all: FAIL stderr of r
hl_same: ok
hl_copy: FAIL files left by
hl_outside: FAIL files left by
hl_outside_same: ok
xattr_same: ok
xattr_value: FAIL files left by
xattr_name: FAIL files left by
xattr_missing: FAIL files left by
xattr_dir: FAIL files left by
xattr_link: FAIL files left by
flags_same: ok
flags_hidden: FAIL files left by
flags_nodump: FAIL files left by
wipe_outside: ok
outside_444: 444 x
flags_uchg_same: ok
flags_uchg_missing: FAIL files left by
flags_after_uchg: ok
flags_uappnd_same: ok
flags_uappnd_missing: FAIL files left by
flags_opaque_same: ok
flags_opaque_missing: FAIL files left by
changed_read: ok
changed_restored: ok
changed_lost: FAIL files left by
changed_written: ok
changed_dir: ok
mtime_same: ok
mtime_value: FAIL files left by
mtime_set: FAIL files left by
time_cp_same: ok
time_cp_other: FAIL files left by
time_mv_same: ok
time_secs_same: ok
time_secs_other: FAIL files left by
time_secs_lost: FAIL files left by
sparse_same: ok
sparse_dense: ok
sparse_moved: FAIL files left by
sparse_block: FAIL files left by
sparse_size: FAIL files left by
system_xattrs: 0
fixture_times: changed
recursive_chmod: 0
wipe: link_refused dir_removed outside_kept
clean: hardlinked_kept symlink_target_kept tree_cleared outside_link_reported other_flags_kept outside_file_kept root_refused swap_link_kept swap_dir_not_entered
clean2: device_refused device_late_refused acl_reported_rest_cleaned newline_cleaned mode000_flags_cleared swapped_mode_kept root000_cleaned root300_cleaned root_mount_refused unreadable_uchg_cleaned
guard: nothere:0 empty:0 marked:0 file:1 m300:1 m000:1
ppc_override: /guest /E/ppc/build/ppcg_host /guest
wipe2: 0:gone 1:kept 2:kept 3:gone 5:kept slash_link_only rm_x_failed_returns
disk: ok low
age: same distinct frac old
times: unchanged - copied 999999899000000000 explicit 999999950000000000 written - changed changed dir_written - dir_explicit True
window: start-3s no start-9s yes end+3s no end+9s yes inside no unchanged no
seek_data: holes_skipped dense_same dense_reads_all
only b: ok: b;diff: 1 ok, 0 fail (0 engine fault), 0 skip (only b);rc=0;
only c: FAIL: no case c was run;diff: 0 ok, 0 fail (0 engine fault), 0 skip (only c);rc=1;'
if [ -n "${DMAC_TEST_CASE:-}" ]; then # one case: its line of WANT, no mutations
	want="$(echo "$WANT" | awk -v n="$DMAC_TEST_CASE:" 'index($0, n) == 1')"
	[ -n "$want" ] || { echo "FAIL: no self-test case $DMAC_TEST_CASE"; exit 2; }
	got="$(selftest "$HERE" "$T/run")"
	[ "$got" = "$want" ] && { echo "ok: $got"; wipe "$T"; exit 0; }
	echo "FAIL: want '$want', got '$got'"; exit 1
fi
got="$(selftest "$HERE" "$T/run")"
if [ "$got" = "$WANT" ]; then echo "ok: diff.sh self-test ($(echo "$WANT" | wc -l | tr -d ' ') cases)"
else echo "FAIL: diff.sh self-test"; diff <(echo "$WANT") <(echo "$got"); exit 1; fi

# mutation probes: each edits a scratch copy and some case must change; up to 8 (no more than the CPUs) run at a
# time, each in its own dir, and the results print in order. A mutation that leaves no result line fails.
MINKB="${DMAC_TEST_MIN_FREE_KB:-1048576}" # below 1 GiB free a mutant's verdict is FAIL (disk full), never killed
nmut=0; JOBS="${DMAC_TEST_JOBS:-$(sysctl -n hw.ncpu)}"; [ "$JOBS" -ge 1 ] 2> /dev/null || JOBS=1; [ "$JOBS" -le 8 ] || JOBS=8
mut() { # NAME FILE OLD NEW
	nmut=$((nmut + 1)); mut1 "$T/mut$nmut" "$@" > "$T/mut$nmut.log" 2>&1 &
	[ $((nmut % JOBS)) != 0 ] || wait
}
mut1() { # DIR NAME FILE OLD NEW
	local d="$1"; shift; wipe "$d" || return; mkdir -p "$d"; cp "$HERE/diff.sh" "$HERE/difftree.py" "$HERE/wipe.sh" "$HERE/paths.sh" "$d/"
	python3 -I - "$d/$2" "$3" "$4" <<'PY' || { echo "FAIL: mutation $1 does not apply"; return; }
import sys
p, old, new = sys.argv[1:]
s = open(p).read()
assert s.count(old) == 1
open(p, "w").write(s.replace(old, new))
PY
	local m f0; f0="$(free_kb "$T")"; m="$(selftest "$d" "$d.run")"
	# a full disk in the middle of a run changes lines and would read as killed: it is a failure, whatever the lines say
	if low_disk "$T" || [ "$f0" -lt "$MINKB" ]; then echo "FAIL: mutation $1: disk full (free before $f0 KiB, after $(free_kb "$T") KiB, below $MINKB)"; return; fi
	if [ "$m" = "$WANT" ]; then echo "PROBE SURVIVED: $1"
	elif [ "$(echo "$m" | wc -l)" != "$(echo "$WANT" | wc -l)" ]; then echo "FAIL: mutation $1: the self-test did not run every case"; diff <(echo "$WANT") <(echo "$m") | cut -c1-200
	else echo "probe killed: $1 ($(diff <(echo "$WANT") <(echo "$m") | grep '^>' | head -1))"
		# the verdict is in the log: a killed mutant's folders go at once (at most one set per job); a survivor's or a failed one's stay to be looked at
		wipe "$d"; wipe "$d.run"; wipe "$d.run.ft"
	fi
}
mut "file contents not hashed" difftree.py 'h.hexdigest()' '"-"'
mut "permission bits not listed" difftree.py 'perm = "%04o" % stat.S_IMODE(st.st_mode)' 'perm = "-"'
mut "symlink target not listed" difftree.py 'os.readlink(p))' '"-")'
mut "trees not compared" diff.sh 'cmp -s "$t.$base.tree" "$t.$r.tree" ||' 'true ||'
mut "status not checked" diff.sh '[ "$(cat "$t.$r.rc")" = "$D_STATUS" ] ||' 'true ||'
mut "signals not engine faults" diff.sh '[ "$rc" -ge 128 ] ||' 'false ||'
mut "any status 70 is an engine fault" diff.sh '[ "$rc" = 70 ] && [ -n' '[ "$rc" = 70 ] || [ -n'
mut "FAIL lines ignored" diff.sh '! grep -q FAIL "$t.m.out" ||' 'true ||'
mut "work dir differs per run" diff.sh 'local w="$D_OUT/work" a=() x' 'local w="$D_OUT/$tag.w" a=() x'
mut "direct run not compared" diff.sh 'then runs+=(d); d_run' 'then d_run'
mut "faults checked in the dmac run only" diff.sh 'for r in m d; do case' 'for r in m; do case'
mut "empty stdout accepted" diff.sh '[ -n "$why" ] || [ -s "$t.m.out" ] || why="no stdout"' 'true'
mut "D_MUST ignored" diff.sh '[ -n "$why" ] || [ -z "$D_MUST" ] ||' 'true ||'
mut "literal not compared" diff.sh '[ -n "$why" ] || [ "$D_HAVE_LITERAL" = 0 ] || cmp -s "$t.lit" "$t.m.out" ||' 'true ||'
mut "stdin not passed" diff.sh '< "$D_STDIN" >' '< /dev/null >'
mut "environment not cleared" diff.sh 'env -i "${D_ENV[@]}"' 'env "${D_ENV[@]}"'
mut "banner not compared" diff.sh '[ -n "$(d_banner "$t.m.err")" ] && [ "$(d_banner "$t.m.err")" = "$(d_banner "$t.d.err")" ] ||' 'true ||'
mut "D_STDERR=all ignored" diff.sh 'if [ -z "$why" ] && [ "$D_STDERR" = all ]; then' 'if false; then'
mut "dotfiles not listed" difftree.py 'for n in dirs + files:' 'for n in [x for x in dirs + files if not x.startswith(".")]:'
mut "unreadable files dropped" difftree.py 'digest = "unreadable"' 'continue'
mut "D_ONLY ignored" diff.sh '[ "${D_ONLY:-$name}" = "$name" ] ||' 'true ||'
mut "D_ONLY without its case accepted" diff.sh '[ -z "${D_ONLY:-}" ] || [ $((D_OK + D_BAD)) -gt 0 ] ||' 'true ||'
mut "fixture failure ignored" diff.sh '|| { echo "cannot set up $w from' '|| true || { echo "cannot set up $w from'
mut "hardlinks not listed" difftree.py 'if len(names) > 1:' 'if False:'
mut "links out of the tree not listed" difftree.py 'if nlink > len(names):' 'if False:'
mut "no slack around the run" difftree.py 'SLACK_NS = 5 * 10**9' 'SLACK_NS = 0'
mut "SEEK_DATA walk reads every block" difftree.py 'blk = max(blk, os.lseek(fd, pos, os.SEEK_DATA) // BLOCK)' 'blk = pos // BLOCK'
mut "dense fallback drops the data" difftree.py 'dense = True' 'break'
mut "xattrs not listed" difftree.py 'for x in xs]' 'for x in []]'
mut "xattr values not hashed" difftree.py 'hashlib.sha256(val).hexdigest()' '"-"'
mut "xattr names not listed" difftree.py 'out.append((name.decode("utf-8", "backslashreplace"), len(val)' 'out.append(("-", len(val)'
mut "xattrs of symlinks followed" difftree.py 'XATTR_NOFOLLOW = 1' 'XATTR_NOFOLLOW = 0'
mut "system xattrs listed" difftree.py 'SYSTEM_XATTRS = {"com.apple.provenance"}' 'SYSTEM_XATTRS = set()'
mut "unreadable xattrs fail" difftree.py 'if e.errno == errno.EACCES:' 'if False:'
mut "flags not listed" difftree.py 'FLAGS_MASK = 0x800F' 'FLAGS_MASK = 0'
mut "nodump flag not listed" difftree.py 'FLAGS_MASK = 0x800F' 'FLAGS_MASK = 0x800E'
mut "hidden flag not listed" difftree.py 'FLAGS_MASK = 0x800F' 'FLAGS_MASK = 0x000F'
mut "flags of the last run not cleared" wipe.sh 'python3 -I -B "$WIPE_HERE/difftree.py" --clean "$d"; rc=$?' 'rc=0'
mut "uchg and uappnd not listed" difftree.py 'FLAGS_MASK = 0x800F' 'FLAGS_MASK = 0x8009'
mut "opaque flag not listed" difftree.py 'FLAGS_MASK = 0x800F' 'FLAGS_MASK = 0x8007'
mut "clean flags a file with names outside" difftree.py 'if st.st_nlink != self.seen.get((st.st_dev, st.st_ino), [0])[0]:' 'if False:'
mut "clean opens links as files" difftree.py '(os.O_SYMLINK if stat.S_ISLNK(st.st_mode) else os.O_NOFOLLOW)' 'os.O_NOFOLLOW'
mut "changed times not listed" difftree.py 'if before is not None and not is_dir:' 'if False:'
mut "the fixture copy keeps its own times" diff.sh 'python3 -I -B "$D_HERE/difftree.py" --age "$w"' 'true'
mut "fixture times whole seconds only" difftree.py '(AGE_BASE + i) * 10**9 + 123456701 + 2 * i' '(AGE_BASE + i) * 10**9'
mut "fixture times equal" difftree.py '(AGE_BASE + i) * 10**9 + 123456701 + 2 * i' 'AGE_BASE * 10**9 + 123456701'
mut "clean enters a link as root" difftree.py 'if not stat.S_ISDIR(st.st_mode):  # a link is refused' 'if False:  # a link is refused'
mut "clean takes a swapped directory" difftree.py 'if (now.st_dev, now.st_ino) != (st.st_dev, st.st_ino):
                self.err(path, "is not the directory the scan saw' 'if False:
                self.err(path, "is not the directory the scan saw'
mut "clean pass 2 enters new directories" difftree.py 'elif self.dirs.get(path) != (st.st_dev, st.st_ino):' 'elif False:'
mut "clean clears every flag" difftree.py 'BLOCKING = 0x6 ' 'BLOCKING = 0xFFFF '
mut "wipe changes modes of files" wipe.sh 'rm -rf -x -- "${d%' 'chmod -R u+rwx "$d" 2> /dev/null; rm -rf -x -- "${d%'
mut "device check skipped before the changes" difftree.py 'self.find_mounts(fd, root, devof(st))' 'pass'
mut "another device met late is only reported" difftree.py 'raise CleanRefused("%s: on another device (a mount point): nothing is removed" % path)' 'self.err(path, "on another device, not entered"); return'
mut "clean stops at the first error" difftree.py 'self.bad += 1' 'raise SystemExit(3)'
mut "mode changed before the swap is looked at" difftree.py 'if (cur.st_dev, cur.st_ino) != (st.st_dev, st.st_ino):' 'if False:'
mut "a full disk is not a failure" wipe.sh '-lt "${MINKB:-1048576}" ]; }' '-lt 0 ]; }'
mut "flags of a mode-000 file not cleared" difftree.py 'os.chflags(name, now.st_flags & ~BLOCKING, follow_symlinks=False)' 'pass'
mut "a directory that cannot be listed passes the guard" wipe.sh 'l="$(ls -A "$d" 2> /dev/null)" || return 1' 'l="$(ls -A "$d" 2> /dev/null)"'
mut "ppc engine takes the guest dir's name" paths.sh 'PPC_ENGINE="$ENGINES/ppc/build/ppcg_host"' 'PPC="$ENGINES/ppc/build/ppcg_host"; PPC_ENGINE="$PPC"'
mut "root not repaired before the search" difftree.py 'self.repair_root(root, st)
            fd = os.open(root, DIR_OPEN)
        try:
            self.find_mounts' 'raise
        try:
            self.find_mounts'
mut "unreadable uchg directory not cleared" difftree.py 'self.flags_by_name(pfd, name, st)' 'pass'
mut "wipe goes on after status 1" wipe.sh 'case "$rc" in 0|3) ;;' 'case "$rc" in 0|1|3) ;;'
mut "wipe follows a link with a slash" wipe.sh 'rm -rf -x -- "${d%"${d##*[!/]}"}"' 'rm -rf -x -- "$d"'
mut "wipe without rm -x" wipe.sh 'rm -rf -x -- "${d%' 'rm -rf -- "${d%'
mut "wipe falls back to a plain rm" wipe.sh 'rm -rf -x -- "${d%"${d##*[!/]}"}"' 'rm -rf -x -- "${d%"${d##*[!/]}"}" || rm -rf -- "${d%"${d##*[!/]}"}"'
mut "wipe removes a refused root" wipe.sh 'case "$rc" in 0|3) ;;' 'case "$rc" in 0|2|3) ;;'
mut "mtimes not listed" difftree.py 'return str(mtime)' 'return None'
mut "every mtime listed" difftree.py ' and not (start - SLACK_NS <= mtime_ns <= end + SLACK_NS)' ''
mut "fixture times not kept apart" difftree.py 'before_ns != mtime_ns and ' ''
mut "snapshot not passed" diff.sh '"$w" "$D_OUT/$tag.snap" >' '"$w" >'
mut "zero blocks hashed" difftree.py 'if buf != ZERO[:len(buf)]:' 'if True:'
mut "block numbers not hashed" difftree.py 'h.update(struct.pack(">QI", blk, len(buf))); h.update(buf)' 'h.update(buf)'
wait
bad=0
for i in $(seq "$nmut"); do cat "$T/mut$i.log"; grep -q '^probe killed: ' "$T/mut$i.log" || { echo "FAIL: mutation $i was not killed"; bad=1; }; done
[ $bad = 0 ] && wipe "$T" # all ok: nothing is kept; after a failure the folder stays, with the logs
exit $bad

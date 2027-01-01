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
T="${OUT:-$REPO/build-macos/dmac}/diff_test"
wipe() { [ ! -e "$1" ] || { python3 -I -B "$HERE/difftree.py" --clean "$1" 2> /dev/null; chmod -R u+rwx "$1"; }; rm -rf "$1"; } # also flagged files (uchg)
wipe "$T"; mkdir -p "$T/bin" && T="$(cd "$T" && pwd -P)" || exit 2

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
prog rrest 'echo hello; printf new > "$1/f"; touch -t 200101010101 "$1/f"'
prog rlost 'echo hello; printf new > "$1/f"'
prog rdir 'echo hello; : > "$1/d/x"'
mkdir -p "$T/fx/d"; printf old > "$T/fx/f"; TZ=UTC touch -t 200101010101 "$T/fx/f" # a fixture file dated 2001 (in UTC, the guests' zone), and a directory
prog mt1 "$B; touch -t 200101010101 \"\$1/out.txt\"; exit 0"
prog mt2 "$B; touch -t 200202020202 \"\$1/out.txt\"; exit 0"
# 64 MiB: APFS keeps a hole in a file only from about that size on (a smaller truncated file reads as all data)
SP='echo hello; truncate -s 67108864 "$1/a"; printf Z | dd of="$1/a" bs=1 seek=%s conv=notrunc 2> /dev/null'
prog sp "$(printf "$SP" 33554432)"
prog spmove "$(printf "$SP" 33554433)"
prog spblock "$(printf "$SP" 34603008)"
prog spsize "$(printf "$SP" 33554432); truncate -s 67108865 \"\$1/a\""
prog spdense 'echo hello; { head -c 33554432 /dev/zero; printf Z; head -c 33554431 /dev/zero; } > "$1/a"'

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
import os, sys; sys.path.insert(0, sys.argv[1]); import difftree as d
r = sys.argv[2]; os.makedirs(r + "/out"); os.makedirs(r + "/tree/d")
flag = lambda p: os.lstat(p).st_flags
for n in ("out/x", "out/z", "tree/f", "tree/d/h"): open(r + "/" + n, "w").close()
os.link(r + "/out/x", r + "/tree/y"); os.symlink("../out/z", r + "/tree/s")
for n in ("out/x", "out/z", "tree/f", "tree/d/h"): os.chflags(r + "/" + n, 2)  # uchg; tree/y is another name of out/x
os.chflags(r + "/tree/s", 2, follow_symlinks=False)  # the link itself is flagged, its target out/z must stay so
os.chflags(r + "/tree/d", 4)  # uappnd
d.clean(r + "/tree")
res = ["hardlinked_kept" if flag(r + "/out/x") else "hardlinked_cleared", "symlink_target_kept" if flag(r + "/out/z") else "symlink_target_cleared",
       "tree_cleared" if not (flag(r + "/tree/f") or flag(r + "/tree/d") or flag(r + "/tree/d/h") or flag(r + "/tree/s")) else "tree_flagged"]
for n in ("out/x", "out/z"): os.chflags(r + "/" + n, 0)
print(*res)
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
	D_OUT="$2"; wipe "$D_OUT"; mkdir -p "$D_OUT"; D_OUT="$(cd "$D_OUT" && pwd -P)"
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
	c flags_uchg_same 0 fuchg fuchg; c flags_uchg_missing 0 fuchg same; c flags_after_uchg 0 ref same
	c flags_uappnd_same 0 fappnd fappnd; c flags_uappnd_missing 0 fappnd same
	c flags_opaque_same 0 fopq fopq; c flags_opaque_missing 0 fopq nodir
	D_FIXTURE="$T/fx"; c changed_read 0 rdonly rdonly; D_FIXTURE="$T/fx"; c changed_restored 0 rrest rrest
	D_FIXTURE="$T/fx"; c changed_lost 0 rrest rlost; D_FIXTURE="$T/fx"; c changed_written 0 rlost rlost; D_FIXTURE="$T/fx"; c changed_dir 0 rdir rdir
	c mtime_same 0 mt1 mt1; c mtime_value 0 mt1 mt2; c mtime_set 0 mt1 same
	c sparse_same 0 sp sp; c sparse_dense 0 sp spdense; c sparse_moved 0 sp spmove; c sparse_block 0 sp spblock; c sparse_size 0 sp spsize
	# fixture files the run did not touch have no mtime line, however old; one it touched does
	local f="$2.ft"; mkdir -p "$f"; : > "$f/old"; touch -t 200101010101 "$f/old"; : > "$f/changed"
	python3 -I "$1/difftree.py" --snapshot "$f" > "$f.snap"; touch -t 200001010000 "$f/changed"
	# the attribute macOS adds to every file is not listed, whatever its value
	: > "$f/prov"; xattr -w com.apple.provenance x "$f/prov" 2> /dev/null
	sel system_xattrs && echo "system_xattrs: $(python3 -I "$1/difftree.py" "$f" | grep -c 'xattr')"
	sel fixture_times && echo "fixture_times: $(python3 -I "$1/difftree.py" "$f" "$f.snap" | awk -F'\t' '$2 == "mtime" { print $1 }' | tr '\n' ' ' | sed 's/ $//')"
	# the 5 s window, on both ends, from fixed start and end values (nothing depends on the load); SEEK_DATA and the dense fallback
	wipe "$f/clean"; sel clean && echo "clean: $(python3 -I -B "$T/clean.py" "$1" "$f/clean")"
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
sparse_same: ok
sparse_dense: ok
sparse_moved: FAIL files left by
sparse_block: FAIL files left by
sparse_size: FAIL files left by
system_xattrs: 0
fixture_times: changed
clean: hardlinked_kept symlink_target_kept tree_cleared
window: start-3s no start-9s yes end+3s no end+9s yes inside no unchanged no
seek_data: holes_skipped dense_same dense_reads_all
only b: ok: b;diff: 1 ok, 0 fail (0 engine fault), 0 skip (only b);rc=0;
only c: FAIL: no case c was run;diff: 0 ok, 0 fail (0 engine fault), 0 skip (only c);rc=1;'
if [ -n "${DMAC_TEST_CASE:-}" ]; then # one case: its line of WANT, no mutations
	want="$(echo "$WANT" | awk -v n="$DMAC_TEST_CASE:" 'index($0, n) == 1')"
	[ -n "$want" ] || { echo "FAIL: no self-test case $DMAC_TEST_CASE"; exit 2; }
	got="$(selftest "$HERE" "$T/run")"
	[ "$got" = "$want" ] && { echo "ok: $got"; exit 0; }
	echo "FAIL: want '$want', got '$got'"; exit 1
fi
got="$(selftest "$HERE" "$T/run")"
if [ "$got" = "$WANT" ]; then echo "ok: diff.sh self-test ($(echo "$WANT" | wc -l | tr -d ' ') cases)"
else echo "FAIL: diff.sh self-test"; diff <(echo "$WANT") <(echo "$got"); exit 1; fi

# mutation probes: each edits a scratch copy and some case must change; up to 8 (no more than the CPUs) run at a
# time, each in its own dir, and the results print in order. A mutation that leaves no result line fails.
nmut=0; JOBS="${DMAC_TEST_JOBS:-$(sysctl -n hw.ncpu)}"; [ "$JOBS" -ge 1 ] 2> /dev/null || JOBS=1; [ "$JOBS" -le 8 ] || JOBS=8
mut() { # NAME FILE OLD NEW
	nmut=$((nmut + 1)); mut1 "$T/mut$nmut" "$@" > "$T/mut$nmut.log" 2>&1 &
	[ $((nmut % JOBS)) != 0 ] || wait
}
mut1() { # DIR NAME FILE OLD NEW
	local d="$1"; shift; wipe "$d"; mkdir -p "$d"; cp "$HERE/diff.sh" "$HERE/difftree.py" "$d/"
	python3 -I - "$d/$2" "$3" "$4" <<'PY' || { echo "FAIL: mutation $1 does not apply"; return; }
import sys
p, old, new = sys.argv[1:]
s = open(p).read()
assert s.count(old) == 1
open(p, "w").write(s.replace(old, new))
PY
	local m; m="$(selftest "$d" "$d.run")"
	if [ "$m" = "$WANT" ]; then echo "PROBE SURVIVED: $1"
	elif [ "$(echo "$m" | wc -l)" != "$(echo "$WANT" | wc -l)" ]; then echo "FAIL: mutation $1: the self-test did not run every case"
	else echo "probe killed: $1 ($(diff <(echo "$WANT") <(echo "$m") | grep '^>' | head -1))"; fi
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
mut "flags of the last run not cleared" diff.sh 'python3 -I -B "$D_HERE/difftree.py" --clean "$w" 2> /dev/null; ' ''
mut "uchg and uappnd not listed" difftree.py 'FLAGS_MASK = 0x800F' 'FLAGS_MASK = 0x8009'
mut "opaque flag not listed" difftree.py 'FLAGS_MASK = 0x800F' 'FLAGS_MASK = 0x8007'
mut "clean flags a file with names outside" difftree.py 'if flags and nlink == len(names):' 'if flags:'
mut "clean follows symlinks" difftree.py 'os.chflags(p, 0, follow_symlinks=False)' 'os.chflags(p, 0)'
mut "changed times not listed" difftree.py 'elif snap and not stat.S_ISDIR(st.st_mode) and rel in before and' 'elif False and'
mut "mtimes not listed" difftree.py 'rows.append("%s\tmtime\t%d" % (rel, st.st_mtime_ns))' 'pass'
mut "every mtime listed" difftree.py ' and not (start - SLACK_NS <= mtime_ns <= end + SLACK_NS)' ''
mut "fixture times not kept apart" difftree.py 'before_ns != mtime_ns and ' ''
mut "snapshot not passed" diff.sh '"$w" "$D_OUT/$tag.snap" >' '"$w" >'
mut "zero blocks hashed" difftree.py 'if buf != ZERO[:len(buf)]:' 'if True:'
mut "block numbers not hashed" difftree.py 'h.update(struct.pack(">QI", blk, len(buf))); h.update(buf)' 'h.update(buf)'
wait
bad=0
for i in $(seq "$nmut"); do cat "$T/mut$i.log"; grep -q '^probe killed: ' "$T/mut$i.log" || { echo "FAIL: mutation $i was not killed"; bad=1; }; done
exit $bad

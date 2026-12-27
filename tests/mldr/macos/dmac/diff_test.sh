#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Self-test of diff.sh without an engine: a stub dmac execs the guest, and shell scripts stand in for guest and host
# build. Each case must end ok, or FAIL with its reason; then mutated copies of diff.sh and difftree.py must each make
# a case end differently. Env: OUT.
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
unset D_ONLY REQUIRE
REPO="$(cd "$HERE/../../../.." && pwd)"
T="${OUT:-$REPO/build-macos/dmac}/diff_test"
[ ! -e "$T" ] || chmod -R u+rwx "$T"; rm -rf "$T"; mkdir -p "$T/bin" && T="$(cd "$T" && pwd -P)" || exit 2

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

# selftest DIR RUN: runs every case with DIR's diff.sh in the work dir RUN; prints one line per case, "name: ok" or "name: FAIL <reason prefix>"
selftest() (
	D_OUT="$2"; [ ! -e "$D_OUT" ] || chmod -R u+rwx "$D_OUT"; rm -rf "$D_OUT"; mkdir -p "$D_OUT"; D_OUT="$(cd "$D_OUT" && pwd -P)"
	DMAC="$T/bin/dmac"; ENGINES=/unused
	. "$1/diff.sh"
	c() { # NAME STATUS REF GUEST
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
	only() { # NAME: cases a and b with D_ONLY=NAME, then the totals
		local n; D_ONLY="$1"; echo "only $1: $({ for n in a b; do D_STATUS=0; dliteral hello; dcase "$n" "$T/bin/same" @W@; done; dsummary; echo "rc=$?"; } 2>&1 | sed 's/ (m + .*//' | tr '\n' ';')"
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
only b: ok: b;diff: 1 ok, 0 fail (0 engine fault), 0 skip (only b);rc=0;
only c: FAIL: no case c was run;diff: 0 ok, 0 fail (0 engine fault), 0 skip (only c);rc=1;'
got="$(selftest "$HERE" "$T/run")"
if [ "$got" = "$WANT" ]; then echo "ok: diff.sh self-test ($(echo "$WANT" | wc -l | tr -d ' ') cases)"
else echo "FAIL: diff.sh self-test"; diff <(echo "$WANT") <(echo "$got"); exit 1; fi

# mutation probes: each edits a scratch copy and some case must change; up to 8 (no more than the CPUs) run at a
# time, each in its own dir, and the results print in order. A mutation that leaves no result line fails.
nmut=0; JOBS="$(sysctl -n hw.ncpu)"; [ "$JOBS" -le 8 ] || JOBS=8
mut() { # NAME FILE OLD NEW
	nmut=$((nmut + 1)); mut1 "$T/mut$nmut" "$@" > "$T/mut$nmut.log" 2>&1 &
	[ $((nmut % JOBS)) != 0 ] || wait
}
mut1() { # DIR NAME FILE OLD NEW
	local d="$1"; shift; rm -rf "$d"; mkdir -p "$d"; cp "$HERE/diff.sh" "$HERE/difftree.py" "$d/"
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
wait
bad=0
for i in $(seq "$nmut"); do cat "$T/mut$i.log"; grep -q '^probe killed: ' "$T/mut$i.log" || { echo "FAIL: mutation $i was not killed"; bad=1; }; done
exit $bad

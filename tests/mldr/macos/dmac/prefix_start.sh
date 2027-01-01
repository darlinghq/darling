#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# dmac run --prefix, offline: recording stub engines at the real engine paths, a temporary HOME, everything under OUT/prefix_start.
# Rows marked G run the real arm64 engine from ENGINES and SKIP without it (a REQUIRE that names arm64 turns the skip into a FAIL).
# Env: DMAC (binary, default built by build.sh), DMAC_SRC (source of the variants some rows build), OUT, ENGINES, REQUIRE.
set -uo pipefail
# the variables this script reads for itself come from nowhere else; ENGINES, REQUIRE, OUT, DMAC and DMAC_SRC are its documented inputs
unset ENGINES_DIR NEGCWD NEGDMAC NEGHOME GODMAC PROCLIMIT XENV SEAM_OUT STUB_RC STUB_DIR
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
S="${OUT:-$REPO/build-macos/dmac}/prefix_start"
. "$REPO/src/startup/mldr/macos/host/host_arch.sh"
. "$HERE/wipe.sh"
MK="$REPO/src/startup/mldr/emu"
DMAC="${DMAC:-$(env -u OUT "$REPO/src/startup/mldr/macos/dmac/build.sh" | tail -1)}"
DMAC="$(cd "$(dirname "$DMAC")" && pwd -P)/$(basename "$DMAC")"
[ -x "$DMAC" ] || { echo "FAIL: no dmac at $DMAC"; exit 2; }
[ "$(id -u)" != 0 ] || { echo "SKIP: prefix_start.sh does not run as root: dmac refuses --prefix with an effective uid of 0, and the read-only rows need modes that bind"; exit 0; }
wipe_dir "$S" || exit 2
mkdir -p "$S" && S="$(cd "$S" && pwd -P)" || exit 2
G="$S/g"; E="$S/eng"; H="$S/users/me"; bad=0
mkdir -p "$G" "$E/dyld/out/test" "$E/fex" "$E/ppc/build" "$H"
# The stub engines record their argv and their environment in the order the engine receives it (a shell would reorder it). They
# are compiled for this host, so dmac finds a Mach-O of its arch; the guest dyld is mapped by the launcher, so its stub is a Mach-O header.
cat > "$S/stub.c" <<'STUB'
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern char **environ;
int main(int argc, char **argv)
{
	char path[4096];
	const char *d = getenv("STUB_DIR"), *rc = getenv("STUB_RC");
	snprintf(path, sizeof path, "%s/argv", d);
	FILE *f = fopen(path, "w");
	for (int i = 0; f && i < argc; i++) fprintf(f, "%s\n", argv[i]);
	if (f) fclose(f);
	snprintf(path, sizeof path, "%s/env", d);
	f = fopen(path, "w");
	for (char **e = environ; f && *e; e++) fprintf(f, "%s\n", *e);
	if (f) fclose(f);
	return rc ? atoi(rc) : 0;
}
STUB
clang -arch "$HOST_ARCH" -O1 -o "$S/stub" "$S/stub.c" || exit 2
for p in "$E/dyld/out/test/launch" "$E/fex/fex_host" "$E/ppc/build/ppcg_host"; do cp "$S/stub" "$p"; done
python3 -I "$MK/ppc/macos/mkguest.py" "$G/ppc"
if [ "$HOST_ARCH" = x86_64 ]; then
	python3 -I "$MK/fex/macos/mkguest.py" "$G/native" --format x86_64; EMULATED=(ppc)
else
	python3 -I - "$G/native" <<'PY'
import struct, sys
open(sys.argv[1], "wb").write(struct.pack("<8I", 0xfeedfacf, 0x0100000c, 0, 2, 0, 0, 0, 0))
PY
	python3 -I "$MK/fex/macos/mkguest.py" "$G/x64" --format x86_64
	python3 -I "$MK/fex/macos/mkguest.py" "$G/i386" --format i386
	EMULATED=(x64 i386 ppc)
fi
cp "$G/native" "$E/dyld/out/test/dyld"
N="$G/native"
DBHOME="$(python3 -I -c 'import os, pwd; print(pwd.getpwuid(os.getuid()).pw_dir)')"

ok() { echo "ok: $1"; }
fail() { echo "FAIL: $1"; bad=1; }
# go ARGS...: dmac run with the stub engines, a clean environment (XENV adds to it) and a time limit; its status is left in $rc
XENV=(); GOERR="$S/err"
go() {
	rm -f "$S/argv" "$S/env"
	env -i HOME="$H" PATH=/usr/bin:/bin STUB_DIR="$S" ${XENV[@]+"${XENV[@]}"} perl -e 'alarm 60; exec @ARGV' "${GODMAC:-$DMAC}" run --engines "$E" "$@" > "$S/out" 2> "$GOERR"; rc=$?
}
# neg NAME CODE MSG ARGS...: a refusal: the status, and a message with the prefix dmac: that names MSG. ENGINES_DIR is the engine dir
# (PROCLIMIT caps the user's processes, so that a fork fails; the default is one with no engine, so that a refusal that failed to happen stops at the engine check, status 67, before anything is written)
neg() {
	local name="$1" code="$2" msg="$3"; shift 3
	local eng="${ENGINES_DIR:-$S/noeng}" pe=(--print-engine) # --print-engine does the prefix checks and then stops, before the engine check and any write
	[ -z "${ENGINES_DIR:-}" ] || pe=() # a row that names an engine folder runs it
	rm -f "$S/argv"
	( [ -z "${PROCLIMIT:-}" ] || ulimit -u "$PROCLIMIT"; [ -z "${NEGCWD:-}" ] || cd "$NEGCWD" || exit 125; exec env -i HOME="${NEGHOME-$H}" PATH=/usr/bin:/bin STUB_DIR="$S" perl -e 'alarm 60; exec @ARGV' "${NEGDMAC:-$DMAC}" run --engines "$eng" ${pe[@]+"${pe[@]}"} "$@" ) > /dev/null 2> "$S/err"; rc=$?
	if [ "$rc" = 142 ]; then fail "$name hung: dmac gave no answer in 60 s"
	elif [ "$rc" = "$code" ] && grep -q "^dmac: .*$msg" "$S/err"; then ok "$name (exit $code)"; else fail "$name rc=$rc want $code msg '$msg': $(cat "$S/err")"; fi
}
# started NAME WANT_ARGV(|-joined, the engine name without its path): go ran, exit 0, the engine got exactly these arguments
started() {
	local name="$1" want="$2" got=""
	[ -f "$S/argv" ] && got="$(sed '1s|.*/||' "$S/argv" | paste -sd'|' -)"
	if [ "$rc" = 0 ] && [ "$got" = "$want" ]; then ok "$name (argv as expected)"; else fail "$name (rc=$rc, argv '$got' want '$want'): $(cat "$GOERR")"; fi
}
fresh() { wipe_dir "$S/p/$1" && mkdir -p "$S/p/$1" && echo "$S/p/$1"; } # an empty folder of its own

# refusals: each gets the engine-less dir, so none of them can write, whatever the code does
mkdir -p "$S/users/m" "$S/users/mex" "$S/users/plain" "$H/inside"; : > "$S/afile"
ln -s / "$S/link-root"; ln -s "$H" "$S/link-home"; ln -s "$S/users" "$S/link-parent"
neg "prefix missing" 64 "$S/nope" --prefix "$S/nope" "$N"
neg "prefix a file" 64 "$S/afile" --prefix "$S/afile" "$N"
neg "prefix /" 64 "/" --prefix / "$N"
neg "prefix a link to /" 64 "/" --prefix "$S/link-root" "$N"
neg "prefix HOME" 64 "$H" --prefix "$H" "$N"
neg "prefix a link to HOME" 64 "$H" --prefix "$S/link-home" "$N"
neg "prefix HOME/." 64 "$H" --prefix "$H/." "$N"
neg "prefix the parent of HOME" 64 "$S/users" --prefix "$S/users" "$N"
neg "prefix the parent of the parent of HOME" 64 "$S" --prefix "$S" "$N"
neg "prefix a link to the parent of HOME" 64 "$S/users" --prefix "$S/link-parent" "$N"
neg "prefix the home of the account database" 64 "$DBHOME" --prefix "$DBHOME" "$N"
neg "prefix the parent of the database home" 64 "$(dirname "$DBHOME")" --prefix "$(dirname "$DBHOME")" "$N"
# macOS knows the home folder by a second name, through the firmlink /System/Volumes/Data, and realpath keeps the name it was given:
# the home folder and every folder above it are refused under both names, and a folder inside it is accepted under both
FL=/System/Volumes/Data
if [ -d "$FL$DBHOME" ] && [ -d "$FL$H" ]; then
	neg "prefix the database home under its second name" 64 "$FL$DBHOME" --prefix "$FL$DBHOME" "$N"
	neg "prefix /Users under its second name" 64 "$FL/Users" --prefix "$FL/Users" "$N"
	neg "prefix the Data volume" 64 "$FL" --prefix "$FL" "$N"
	neg "prefix /System/Volumes" 64 "/System/Volumes" --prefix /System/Volumes "$N"
	neg "prefix /System" 64 "/System" --prefix /System "$N"
	neg "prefix HOME under its second name" 64 "$FL$H" --prefix "$FL$H" "$N"
	neg "prefix the parent of HOME under its second name" 64 "$FL$S/users" --prefix "$FL$S/users" "$N"
	# HOME itself spelled through the firmlink: the same folders, named the usual way, are still refused (identity, not text)
	NEGHOME="$FL$H" neg "prefix HOME named the usual way, HOME spelled through the firmlink" 64 "$H" --prefix "$H" "$N"
	NEGHOME="$FL$H" neg "prefix the parent of HOME named the usual way, HOME spelled through the firmlink" 64 "$S/users" --prefix "$S/users" "$N"
else echo "SKIP firmlink rows: this machine has no second name $FL for the folders"; fi
neg "--prefix twice" 64 "--prefix given twice" --prefix "$S/users/plain" --prefix "$S/users/plain" "$N"
neg "--prefix and another --root" 64 "different folders" --prefix "$S/users/plain" --root "$S/users/mex" "$N"
neg "--prefix and a --root that is missing" 64 "different folders" --prefix "$S/users/plain" --root "$S/nope" "$N"
for g in "${EMULATED[@]}"; do neg "--prefix with a $g guest" 64 "--prefix is only accepted for a native" --prefix "$S/users/plain" "$G/$g"; done
# a start that is refused at the engine check writes nothing into the prefix (no engine: 67)
P="$(fresh p-noeng)"
ENGINES_DIR="$S/noeng" neg "a missing engine stops before the prefix is touched" 67 "not found" --prefix "$P" "$N"
[ -z "$(ls -A "$P")" ] && ok "a refused start leaves the prefix empty (nothing written)" || fail "a refused start leaves the prefix empty (it wrote: $(ls -A "$P"))"

# accepted: the folder beside and the folder inside HOME start the engine, with the resolved folder as its --root
L="$E/dyld/out/test/dyld"
P="$S/users/mex"; go --prefix "$P" "$N" a; started "a folder beside HOME whose name begins with HOME's is accepted" "launch|--root|$P|$L|$N|a"
P="$S/users/m"; go --prefix "$P" "$N"; started "a folder beside HOME with the same first letters is accepted" "launch|--root|$P|$L|$N"
P="$H/inside"; go --prefix "$P" "$N"; started "a folder inside HOME is accepted" "launch|--root|$P|$L|$N"
if [ -d "$FL$H" ]; then
	P="$FL$H/inside"; go --prefix "$P" "$N"; started "a folder inside HOME is accepted under its second name" "launch|--root|$P|$L|$N"
fi
P="$S/users/plain"; ln -s "$P" "$S/link-plain"
go --prefix "$S/link-plain" "$N"; started "the engine gets the resolved folder, not the link" "launch|--root|$P|$L|$N"
go --prefix "$P/../plain" "$N"; started "the engine gets the folder without dot-dot" "launch|--root|$P|$L|$N"
go --prefix "$P" --root "$P/." "$N"; started "--prefix and --root of the same folder" "launch|--root|$P|$L|$N"
go --vchroot --prefix "$P" "$N" x; started "--vchroot needs no --root next to --prefix" "launch|--root|$P|--vchroot|$L|$N|x"
go --prefix "$P" "$N" --prefix; started "an option after PROG is the guest's own" "launch|--root|$P|$L|$N|--prefix"

tree() { python3 -I -B "$HERE/difftree.py" "$1"; }
ME="$(id -un)"
# mkcomplete DIR: a prefix that has all three account files and the two links, made by hand, independent of dmac
mkcomplete() {
	mkdir -p "$1/private/etc" "$1/private/var/run"
	for f in passwd master.passwd group; do echo "$ME:x" > "$1/private/etc/$f"; chmod 644 "$1/private/etc/$f"; done
	ln -s ../var/run/resolv.conf "$1/private/etc/resolv.conf"; ln -s /Volumes/SystemRoot/private/var/run/resolv.conf "$1/private/var/run/resolv.conf"
}
# row 1: a first start in an empty prefix makes the account files and the links, then the engine starts
P="$(fresh first)"; go --prefix "$P" "$N" a b
started "first start in an empty prefix reaches the engine" "launch|--root|$P|$L|$N|a|b"
got="$(cd "$P/private/etc" && stat -f '%Lp %N' group master.passwd passwd | paste -sd' ' -)"
[ "$got" = "644 group 644 master.passwd 644 passwd" ] && ok "the three account files are there with mode 0644" || fail "account files and modes: $got"
[ "$(readlink "$P/private/etc/resolv.conf")" = ../var/run/resolv.conf ] && [ "$(readlink "$P/private/var/run/resolv.conf")" = /Volumes/SystemRoot/private/var/run/resolv.conf ] &&
	ok "the two resolv.conf links point where core's header says" || fail "resolv.conf links: $(readlink "$P/private/etc/resolv.conf") $(readlink "$P/private/var/run/resolv.conf")"
grep -q "^$ME:" "$P/private/etc/passwd" && grep -q "^$ME:" "$P/private/etc/master.passwd" && grep -q "$ME" "$P/private/etc/group" &&
	ok "the files hold the host's login name" || fail "the files lack the login name $ME"
tree "$P" > "$S/tree-first"
go --prefix "$P" "$N"; [ "$rc" = 0 ] && [ "$(tree "$P")" = "$(cat "$S/tree-first")" ] && ok "a second start changes nothing in the prefix" || fail "a second start changed the prefix (rc $rc)"
P2="$(fresh handmade)"; mkcomplete "$P2"; tree "$P2" > "$S/tree-hand"; go --prefix "$P2" "$N"
[ "$rc" = 0 ] && [ "$(tree "$P2")" = "$(cat "$S/tree-hand")" ] && ok "a prefix made by hand is left as it is" || fail "a prefix made by hand was changed (rc $rc)"

# --print-engine shows the resolved root and prepares nothing
P="$(fresh print)"; go --prefix "$P" --print-engine "$N"
grep -qx "arg $P" "$S/out" && [ -z "$(ls -A "$P")" ] && [ ! -e "$S/argv" ] && ok "--print-engine with --prefix writes nothing and starts nothing" || fail "--print-engine wrote into the prefix or started an engine: $(ls -A "$P")"

# row 5: plain --root never writes
P="$(fresh rootonly)"; go --root "$P" "$N"; started "plain --root starts the engine" "launch|--root|$P|$L|$N"
[ -z "$(ls -A "$P")" ] && ok "plain --root leaves an empty folder empty (nothing written)" || fail "plain --root leaves an empty folder empty (it wrote: $(ls -A "$P"))"
P2="$(fresh rootfull)"; mkcomplete "$P2"; tree "$P2" > "$S/tree-full"; go --root "$P2" "$N"
[ "$(tree "$P2")" = "$(cat "$S/tree-full")" ] && ok "plain --root leaves a complete prefix as it was" || fail "plain --root changed a prefix"

# rows 3 and 4 need a user that the file modes bind
# row 3: a complete prefix that is read-only starts, and nothing is written
P="$(fresh ro-full)"; mkcomplete "$P"
chmod 444 "$P/private/etc/passwd" "$P/private/etc/master.passwd" "$P/private/etc/group"
chmod 555 "$P/private/etc" "$P/private/var/run" "$P/private/var" "$P/private" "$P"
tree "$P" > "$S/tree-ro"; go --prefix "$P" "$N"
started "a complete read-only prefix starts" "launch|--root|$P|$L|$N"
[ "$(tree "$P")" = "$(cat "$S/tree-ro")" ] && [ ! -s "$GOERR" ] && ok "a complete read-only prefix is not written and nothing is reported" || fail "read-only complete prefix: changed or reported: $(cat "$GOERR")"
# row 4: a read-only prefix that lacks files is core's rule: reported, and the guest still starts
P="$(fresh ro-part)"; mkdir -p "$P/private/etc"; chmod 555 "$P/private/etc" "$P/private" "$P"
tree "$P" > "$S/tree-part"; go --prefix "$P" "$N"
started "a read-only prefix with missing files still starts" "launch|--root|$P|$L|$N"
grep -q '^launcher: account files not written' "$GOERR" && [ "$(tree "$P")" = "$(cat "$S/tree-part")" ] && ok "a read-only prefix with missing files: reported by the launcher, nothing written" || fail "read-only incomplete prefix: $(cat "$GOERR")"
wipe_dir "$S/p/ro-full"; wipe_dir "$S/p/ro-part" # the folders without write permission do not stay behind

# exit 72: the prefix cannot be prepared (a fork that fails leaves the account unread), and no engine starts
P="$(fresh unready)"
ENGINES_DIR="$E" PROCLIMIT=1 neg "a prefix that cannot be prepared" 72 "the prefix $P cannot be prepared" --prefix "$P" "$N"
[ ! -e "$S/argv" ] && ok "no engine starts after status 72" || fail "an engine started after status 72"

# row 7: the four launchd names, plain, with GUEST_ in front and both, are gone from what the engine gets; neighbours stay
NAMES='LAUNCHD_SOCKET|__LAUNCHD_FD|__USE_SYSTEM_LAUNCHD|SUDO_COMMAND'
seen() { grep -E "^(GUEST_)*($NAMES)=" "$S/env" | cut -d= -f1 | paste -sd' ' -; }
envrow() { # NAME ENTRIES...: one start with these entries added; none of the four may arrive, in any form
	local name="$1"; shift
	P="$(fresh env)"; XENV=("$@" LAUNCHD_SOCKET_X=1 GUEST_FOO=1 XGUEST_LAUNCHD_SOCKET=1 MARK=kept); go --prefix "$P" "$N"; XENV=()
	[ "$rc" = 0 ] && [ -z "$(seen)" ] && ok "env scrub $name: the engine sees none of the four names" || fail "env scrub $name: rc $rc, the engine sees: $(seen)"
	[ "$(grep -cE '^(LAUNCHD_SOCKET_X=1|GUEST_FOO=1|XGUEST_LAUNCHD_SOCKET=1|MARK=kept)$' "$S/env")" = 4 ] && ok "env neighbours $name: look-alikes and other variables still arrive" || fail "env neighbours $name: a neighbour is missing: $(cat "$S/env")"
}
envrow plain LAUNCHD_SOCKET=/s __LAUNCHD_FD=3 __USE_SYSTEM_LAUNCHD=1 SUDO_COMMAND=x
envrow "with GUEST_" GUEST_LAUNCHD_SOCKET=/s GUEST___LAUNCHD_FD=3 GUEST___USE_SYSTEM_LAUNCHD=1 GUEST_SUDO_COMMAND=x
envrow "with GUEST_GUEST_" GUEST_GUEST_LAUNCHD_SOCKET=/s GUEST_GUEST___LAUNCHD_FD=3 GUEST_GUEST___USE_SYSTEM_LAUNCHD=1 GUEST_GUEST_SUDO_COMMAND=x
envrow "plain and with GUEST_" LAUNCHD_SOCKET=/s GUEST_LAUNCHD_SOCKET=/t __LAUNCHD_FD=3 GUEST___LAUNCHD_FD=4 __USE_SYSTEM_LAUNCHD=1 GUEST___USE_SYSTEM_LAUNCHD=1 SUDO_COMMAND=x GUEST_SUDO_COMMAND=y
# the scrub shortens the vector in place: names first, last and next to each other, plain and with GUEST_, must leave the rest in order
P="$(fresh order)"; rm -f "$S/argv" "$S/env"
env -i LAUNCHD_SOCKET=/s GUEST_LAUNCHD_SOCKET=/t ORD_1=a __LAUNCHD_FD=3 GUEST___USE_SYSTEM_LAUNCHD=1 SUDO_COMMAND=x ORD_2=b GUEST_GUEST_SUDO_COMMAND=y ORD_3=c \
	HOME="$H" PATH=/usr/bin:/bin STUB_DIR="$S" ORD_4=d __USE_SYSTEM_LAUNCHD=1 GUEST___LAUNCHD_FD=4 ORD_5=e LAUNCHD_SOCKET_X=1 GUEST_SUDO_COMMAND=z __LAUNCHD_FD=5 \
	perl -e 'alarm 60; exec @ARGV' "$DMAC" run --engines "$E" --prefix "$P" "$N" > /dev/null 2>&1; rc=$?
[ "$rc" = 0 ] && [ -z "$(seen)" ] && [ "$(grep -E '^(ORD_[0-9]|LAUNCHD_SOCKET_X)=' "$S/env" | paste -sd' ' -)" = "ORD_1=a ORD_2=b ORD_3=c ORD_4=d ORD_5=e LAUNCHD_SOCKET_X=1" ] &&
	ok "env scrub order: names first, last and side by side go, every other entry arrives in its order" || fail "env scrub order: rc $rc, sees '$(seen)', others: $(grep -E '^(ORD_|LAUNCHD_SOCKET_X)' "$S/env" | paste -sd' ' -)"
# the execv must take its environment from `environ`, which a setenv in dmac moves away from the vector main was given: a copy of
# dmac that sets 300 variables right before the execv, every one of which must arrive together with the entries set outside
PADSRC="$S/padsrc"; mkdir -p "$PADSRC"; cp "${DMAC_SRC:-$REPO/src/startup/mldr/macos/dmac}"/*.[ch] "$PADSRC/"
if python3 -I - "$PADSRC/dmac.c" <<'PYEND'
import sys
p = sys.argv[1]; s = open(p).read(); a = "const struct launch *l = ctx;\n"
sys.exit(1) if s.count(a) != 1 else open(p, "w").write(s.replace(a, a + '\tfor (int k = 0; k < 300; k++) { char n[32]; snprintf(n, sizeof n, "DMAC_PAD_%d", k); setenv(n, "x", 1); }\n'))
PYEND
then
	GODMAC="$(DMAC_SRC="$PADSRC" OUT="$S/padbin" "$REPO/src/startup/mldr/macos/dmac/build.sh" | tail -1)"
	P="$(fresh moved)"; XENV=(LAUNCHD_SOCKET=/s GUEST_SUDO_COMMAND=x MARK=kept MARK2=also); go --prefix "$P" "$N"; XENV=(); GODMAC=
	[ "$rc" = 0 ] && [ "$(grep -c '^DMAC_PAD_[0-9]*=x$' "$S/env")" = 300 ] && grep -qx MARK=kept "$S/env" && grep -qx MARK2=also "$S/env" && [ -z "$(seen)" ] &&
		ok "env moved by setenv in dmac: the environment arrives whole and scrubbed" || fail "env moved by setenv in dmac: rc $rc, $(grep -c '^DMAC_PAD_' "$S/env") of 300 pad entries, sees: $(seen)"
else fail "env moved by setenv in dmac: the anchor 'const struct launch *l = ctx;' is not in dmac.c once"; fi

# row 2: two first starts at once, released together through a pipe; both reach the engine and the prefix is the same as after one
race() { # ROUNDS
	local r w bads=0 P gate="$S/gate"
	grep -q private/etc/passwd "$S/tree-first" || { fail "race: the reference listing of a first start has no passwd"; return; }
	for r in $(seq 1 "$1"); do
		P="$(fresh race)"; rm -f "$gate"; mkfifo "$gate"; mkdir -p "$S/race-a" "$S/race-b"; rm -f "$S"/race-?/argv
		for w in a b; do
			( read -r -n1 < "$gate"; exec env -i HOME="$H" PATH=/usr/bin:/bin STUB_DIR="$S/race-$w" perl -e 'alarm 60; exec @ARGV' "$DMAC" run --engines "$E" --prefix "$P" "$N" ) > /dev/null 2> "$S/race-$w/err" &
		done
		exec 8> "$gate"; printf xx >&8; wait; exec 8>&-
		[ -f "$S/race-a/argv" ] && [ -f "$S/race-b/argv" ] && [ "$(tree "$P")" = "$(cat "$S/tree-first")" ] && [ ! -s "$S/race-a/err" ] && [ ! -s "$S/race-b/err" ] || { bads=$((bads + 1)); echo "round $r: $(ls "$S"/race-?/argv 2>&1 | tr '\n' ' ') $(cat "$S"/race-?/err)"; }
	done
	[ "$bads" = 0 ] && ok "race: $1 rounds of two first starts at once, both reach the engine, every file is complete, no temporary file is left" || fail "race: $bads of $1 rounds went wrong"
}
race 50

# The home check does not stop at what it cannot find out. S1: a home folder that cannot be resolved for another reason than being
# absent (mode 000 on its parent), refused; absent (ENOENT, ENOTDIR), no home.
mkdir -p "$S/noaccess/home"; chmod 000 "$S/noaccess"
NEGHOME="$S/noaccess/home" neg "HOME that cannot be resolved" 64 "cannot check it against the home folder: cannot resolve the home folder $S/noaccess/home: Permission denied" --prefix "$S/users/plain" "$N"
chmod 700 "$S/noaccess"
P="$S/users/plain"; XH="$H"; H="$S/absent/home"; go --prefix "$P" "$N"; started "HOME that does not exist is no home (ENOENT)" "launch|--root|$P|$L|$N"
H="$S/afile/home"; go --prefix "$P" "$N"; started "HOME below a file is no home (ENOTDIR)" "launch|--root|$P|$L|$N"; H="$XH"

# F2: the home folder is itself a link: the folder that holds the link is refused too
mkdir -p "$S/other/home" "$S/u2"; ln -sfn "$S/other/home" "$S/u2/me"
NEGHOME="$S/u2/me" neg "the folder that holds a HOME that is a link" 64 "$S/u2 is a home folder" --prefix "$S/u2" "$N"
# N1: a HOME given by its /.vol/DEVICE/INODE name opens but realpath says ENOENT for it; that is not "no home"
VOLH="/.vol/$(stat -f %d/%i "$S/other/home")"
if [ -d "$VOLH" ]; then NEGHOME="$VOLH" neg "a HOME given by its /.vol name is not taken for no home" 64 "exists but cannot be resolved" --prefix "$S/users/plain" "$N"
else echo "SKIP HOME by its /.vol name: $VOLH does not open"; fi
# N1b: a /.vol name of a home below a closed folder: stat says EACCES, which is not "no home"
mkdir -p "$S/closed/home"; VOLC="/.vol/$(stat -f %d/%i "$S/closed/home")"; chmod 000 "$S/closed"
NEGHOME="$VOLC" neg "a HOME given by its /.vol name below a closed folder is refused" 64 "cannot check it against the home folder: cannot resolve the home folder $VOLC: Permission denied" --prefix "$S/users/plain" "$N"
chmod 700 "$S/closed"
# M13: a relative HOME that is a link: the folder that holds the link is refused, so the name as given is made absolute and walked
mkdir -p "$S/u3"; ln -sfn "$S/other/home" "$S/u3/me"
NEGCWD="$S" NEGHOME="u3/me" neg "the folder that holds a relative HOME that is a link" 64 "$S/u3 is a home folder" --prefix "$S/u3" "$N"
# M1: a home folder that cannot be opened is not "no home"
mkdir -p "$S/nopen"; chmod 000 "$S/nopen"
NEGHOME="$S/nopen" neg "a HOME that cannot be opened" 64 "cannot open the home folder" --prefix "$S/users/plain" "$N"
chmod 700 "$S/nopen"
# M8: --print-engine takes the same checks (every neg row above runs with it): the home folder, by name
neg "--print-engine with the home folder is refused too" 64 "is a home folder" --print-engine --prefix "$H" "$N"
# F3: a prefix with the three account files but no links or private/var/run: the links are made, the files stay as they are
P="$(fresh nolinks)"; mkdir -p "$P/private/etc"; for f in passwd master.passwd group; do echo "$ME:x" > "$P/private/etc/$f"; chmod 644 "$P/private/etc/$f"; done
go --prefix "$P" "$N"; started "a prefix with the files but no links starts" "launch|--root|$P|$L|$N"
[ "$(readlink "$P/private/etc/resolv.conf")" = ../var/run/resolv.conf ] && [ -L "$P/private/var/run/resolv.conf" ] && [ "$(cat "$P/private/etc/passwd")" = "$ME:x" ] &&
	ok "a prefix with the files but no links gets the two links and private/var/run, and keeps its files" || fail "links missing or files changed in a prefix without links"
# S2 and S3 need a lookup that fails and an effective uid of 0: copies of dmac with their own getpwuid_r and geteuid, made here from the
# source, never switches of the normal binary (which reads no variable but HOME and DMAC_ENGINES).
seam() { # NAME C_CODE: a copy of dmac with the code after the includes; its path on stdout
	local d="$S/seam-$1"; mkdir -p "$d"; cp "${DMAC_SRC:-$REPO/src/startup/mldr/macos/dmac}"/*.[ch] "$d/"
	python3 -I - "$d/dmac.c" "$2" <<'PYEND' || return 1
import sys
p, code = sys.argv[1:3]; s = open(p).read(); a = "#ifndef DMAC_DEFAULT_ENGINES\n"
sys.exit(1) if s.count(a) != 1 else open(p, "w").write(s.replace(a, code + "\n" + a))
PYEND
	DMAC_SRC="$d" OUT="$d/bin" "$REPO/src/startup/mldr/macos/dmac/build.sh" | tail -1
}
cesc() { printf '%s' "$1" | sed 's/[\\"]/\\&/g'; } # a path as the inside of a C string
ACCT='static int seam_fill(struct passwd *pw, char *b, struct passwd **res) { pw->pw_dir = b; strcpy(b, "'"$(cesc "$H")"'"); *res = pw; return 0; }'
# the account lookup answers ERANGE for a buffer below 8 KiB, then gives the home folder $H
RANGE="$(seam erange "$ACCT"'
#define getpwuid_r seam_getpwuid_r
static int seam_getpwuid_r(uid_t u, struct passwd *pw, char *b, size_t n, struct passwd **res) { (void)u; if (n < 8192) return ERANGE; return seam_fill(pw, b, res); }')"
FAILS="$(seam eio '#define getpwuid_r seam_getpwuid_r
static int seam_getpwuid_r(uid_t u, struct passwd *pw, char *b, size_t n, struct passwd **res) { (void)u; (void)pw; (void)b; (void)n; *res = NULL; return 5; }')"
EMPTY="$(seam empty '#define getpwuid_r seam_getpwuid_r
static int seam_getpwuid_r(uid_t u, struct passwd *pw, char *b, size_t n, struct passwd **res) { (void)u; (void)pw; (void)b; (void)n; *res = NULL; return 0; }')"
PERM="$(seam eperm '#define getpwuid_r seam_getpwuid_r
static int seam_getpwuid_r(uid_t u, struct passwd *pw, char *b, size_t n, struct passwd **res) { (void)u; (void)pw; (void)b; (void)n; *res = NULL; return 1; }')"
NOHOME="$(seam nohome '#define getpwuid_r seam_getpwuid_r
static int seam_getpwuid_r(uid_t u, struct passwd *pw, char *b, size_t n, struct passwd **res) { (void)u; (void)n; pw->pw_dir = b; b[0] = 0; *res = pw; return 0; }')"
REL="$(seam relhome '#define getpwuid_r seam_getpwuid_r
static int seam_getpwuid_r(uid_t u, struct passwd *pw, char *b, size_t n, struct passwd **res) { (void)u; (void)n; pw->pw_dir = b; strcpy(b, "relhome"); *res = pw; return 0; }')"
LONG="$(seam longhome '#define getpwuid_r seam_getpwuid_r
static int seam_getpwuid_r(uid_t u, struct passwd *pw, char *b, size_t n, struct passwd **res) { (void)u; if (n < 8192) return ERANGE; pw->pw_dir = b; b[0] = 47; memset(b + 1, 97, 4000); b[4001] = 0; *res = pw; return 0; }')"
STATS="$(seam stat '#define stat(a, b) seam_stat(a, b)
static int seam_stat(const char *p, struct stat *st) { if (strcmp(p, "'"$(cesc "$S/users")"'") == 0) { errno = EACCES; return -1; } return (stat)(p, st); }')"
PREP="$(seam prepare '#define pfx_prepare(p, o) seam_prepare(p, o)
static int seam_prepare(const char *p, const struct pfx_ops *o) { FILE *f = fopen(getenv("SEAM_OUT"), "w"); if (f) { fputs(p, f); fclose(f); } return (pfx_prepare)(p, o); }')"
UID0="$(seam uid0 '#define getuid seam_getuid
static uid_t seam_getuid(void) { return 0; }')"
ROOT="$(seam root '#define geteuid seam_geteuid
static __attribute__((unused)) uid_t seam_geteuid(void) { return 0; }')"
if [ -z "$REL" ] || [ -z "$LONG" ] || [ -z "$STATS" ] || [ -z "$PREP" ] || [ -z "$UID0" ] || [ -z "$PERM" ] || [ -z "$NOHOME" ] || [ -z "$RANGE" ] || [ -z "$FAILS" ] || [ -z "$EMPTY" ] || [ -z "$ROOT" ]; then fail "a seam copy of dmac did not build"
else
	# ERANGE and then success is a normal lookup: the account's home ($H, with another HOME) is still refused, and a plain folder starts
	ENGINES_DIR="$E" NEGHOME="$S/absent" NEGDMAC="$RANGE" neg "the account lookup is retried after ERANGE, its home is refused" 64 "$H is a home folder" --prefix "$H" "$N"
	P="$(fresh seam-range)"; mkcomplete "$P"; GODMAC="$RANGE" go --prefix "$P" "$N"; started "a lookup that needs a second try starts a complete prefix" "launch|--root|$P|$L|$N"
	for w in FAILS:"the lookup fails" EMPTY:"the lookup finds no entry" PERM:"the lookup fails with EPERM" NOHOME:"the entry has an empty home folder" REL:"the entry has a relative home folder" LONG:"the entry has a home folder that does not fit"; do
		var="${w%%:*}" what="${w#*:}"; bin="${!var}"
		P="$(fresh seam-complete)"; mkcomplete "$P"; tree "$P" > "$S/tree-sc"; GODMAC="$bin" go --prefix "$P" "$N"
		started "$what and the prefix is complete: it starts" "launch|--root|$P|$L|$N"
		[ "$(tree "$P")" = "$(cat "$S/tree-sc")" ] && ok "$what and the prefix is complete: nothing is written" || fail "$what and the prefix is complete: the prefix changed"
		P="$(fresh seam-part)"; mkdir -p "$P/private/etc"; : > "$P/private/etc/passwd"; tree "$P" > "$S/tree-sp"
		ENGINES_DIR="$E" NEGDMAC="$bin" neg "$what and the prefix lacks a file: refused" 64 "the prefix has no master.passwd" --prefix "$P" "$N"
		[ "$(tree "$P")" = "$(cat "$S/tree-sp")" ] && [ ! -e "$S/argv" ] && ok "$what and the prefix lacks a file: nothing written, no engine" || fail "$what and the prefix lacks a file: written or started"
		ENGINES_DIR="$E" NEGHOME="$H" NEGDMAC="$bin" neg "$what and the prefix is the HOME folder: refused" 64 "$H is a home folder" --prefix "$H" "$N"
	done
	# S3: an effective uid of 0 refuses --prefix, plain --root is not touched
	NEGDMAC="$ROOT" neg "an effective uid of 0 refuses --prefix" 64 "effective uid of 0" --prefix "$S/users/plain" "$N"
	NEGDMAC="$UID0" neg "a real uid of 0 refuses --prefix" 64 "real or effective uid of 0" --prefix "$S/users/plain" "$N"
	# a folder above home that cannot be examined (the seam refuses stat of $S/users, the folder above the temporary home that the script makes itself)
	NEGDMAC="$STATS" neg "a folder above home that cannot be examined" 64 "cannot examine a folder of" --prefix "$S/users/plain" "$N"
	# pfx_prepare gets the resolved folder, not the name as given
	ln -sfn "$S/p/seam-prep" "$S/link-prep"; P="$(fresh seam-prep)"; XENV=(SEAM_OUT="$S/prepared"); GODMAC="$PREP" go --prefix "$S/link-prep" "$N"; XENV=()
	started "a prefix given as a link starts" "launch|--root|$P|$L|$N"
	[ "$(cat "$S/prepared" 2>/dev/null)" = "$P" ] && ok "pfx_prepare gets the resolved folder, not the link (checked by a seam)" || fail "pfx_prepare gets the resolved folder, not the link (it got '$(cat "$S/prepared" 2>/dev/null)', want $P)"
	# without a known account: / and the Data volume (which hold the users' homes and have account files of their own), a HOME that
	# is not set or does not exist, and a direct child of /Users are refused; the checks stop at --print-engine, nothing is started
	NEGDMAC="$FAILS" neg "no account is known: / is refused" 64 "is /Users or holds it" --prefix / "$N"
	[ ! -d "$FL" ] || NEGDMAC="$FAILS" neg "no account is known: the Data volume is refused" 64 "is /Users or holds it" --prefix "$FL" "$N"
	[ ! -d /Users ] || NEGDMAC="$FAILS" neg "no account is known: /Users is refused" 64 "is /Users or holds it" --prefix /Users "$N"
	NEGHOME="" NEGDMAC="$FAILS" neg "no account is known and HOME is empty" 64 "HOME is not a folder that exists" --prefix "$S/users/plain" "$N"
	NEGHOME="$S/absent" NEGDMAC="$FAILS" neg "no account is known and HOME does not exist" 64 "HOME is not a folder that exists" --prefix "$S/users/plain" "$N"
	if [ -d /Users/Shared ]; then NEGDMAC="$FAILS" neg "no account is known: a folder directly inside /Users is refused" 64 "directly inside /Users" --prefix /Users/Shared "$N"
	else echo "SKIP no account and a folder inside /Users: there is no /Users/Shared"; fi
	# M12: a direct child of /Users under the Data volume name: by identity, not by the text of the parent
	if [ -d "$FL/Users/Shared" ]; then NEGDMAC="$FAILS" neg "no account is known: a direct child of /Users under its second name is refused" 64 "directly inside /Users" --prefix "$FL/Users/Shared" "$N"
	else echo "SKIP no account and a folder inside $FL/Users: there is no $FL/Users/Shared"; fi
	P="$S/users/plain"; GODMAC="$ROOT" go --root "$P" "$N"; started "an effective uid of 0 does not touch plain --root" "launch|--root|$P|$L|$N"
fi
# a complete prefix needs no account reader, so a start where no process can be forked (no lookup by child) still works
P="$(fresh noproc)"; mkcomplete "$P"; rm -f "$S/argv"
( ulimit -u 1; exec env -i HOME="$H" PATH=/usr/bin:/bin STUB_DIR="$S" perl -e 'alarm 60; exec @ARGV' "$DMAC" run --engines "$E" --prefix "$P" "$N" ) > /dev/null 2> "$GOERR"; rc=$?
started "a complete prefix starts although the account reader could not fork" "launch|--root|$P|$L|$N"
# the normal binary has no switch: the only variables it reads are HOME and DMAC_ENGINES
[ "$(grep -ho 'getenv("[A-Za-z_]*")' "$REPO"/src/startup/mldr/macos/dmac/dmac*.c | sort -u | paste -sd' ' -)" = 'getenv("DMAC_ENGINES") getenv("HOME")' ] && ok "the sources of dmac read no variable but HOME and DMAC_ENGINES" || fail "dmac reads another variable"
! strings "$DMAC" | grep -q -e seam_ && ok "the normal binary holds no seam" || fail "the normal binary holds a seam"

# G: the real arm64 engine starts prefix_guest.c in a fresh prefix. The guest is compiled here against the headers and the libSystem stub
# of this tree (no engine is built), and runs with the libSystem ENGINES holds. That libSystem has no getpwuid, so the guest reads the
# login name from the passwd file the launcher wrote, and prints its environment. The launcher there may predate launchd_env.h: it
# passes LAUNCHD_SOCKET on to a guest, so the guest seeing none of the four names is dmac's scrub alone.
build_guest() {
	local f=(-arch arm64 -O1 -Wall -nostdinc -isystem "$LS/libc/include" -isystem "$(clang -print-resource-dir)/include" -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains) # arch-lint: guest
	clang "${f[@]}" -L"$LS" -lSystem "$HERE/prefix_guest.c" -o "$S/prefix_guest" && codesign -s - -f "$S/prefix_guest"
}
. "$HERE/host_engines.sh"
ENG="${ENGINES:-$REPO/build-macos}"; LCH="$ENG/dyld/out/test/launch"; ALIBC="${ARM64_LIBC:-$ENG/dyld/out/libc}"; LS="$REPO/src/startup/mldr/macos/libsystem"
if why="$(no_engine arm64)"; then echo "SKIP G rows: $why"; skipped=1
elif [ ! -x "$LCH" ] || [ ! -f "$ENG/dyld/out/test/dyld" ] || [ ! -f "$ALIBC/root/usr/lib/libSystem.B.dylib" ]; then echo "SKIP G rows: src/startup/mldr/macos/dyld-port/run.sh and libc.sh leave the engine and libSystem under $ENG"; skipped=1
elif ! build_guest > "$S/guest-build.log" 2>&1; then
	fail "G: the guest did not build: $(head -c 300 "$S/guest-build.log")"
else
	P="$(fresh real)"; mkdir -p "$P/usr/lib" "$P/app"; cp "$ALIBC/root/usr/lib/libSystem.B.dylib" "$P/usr/lib/"; cp "$S/prefix_guest" "$P/app/prefix_guest"
	env -i HOME="$H" PATH=/usr/bin:/bin LIBC_T=abc MARK=kept LAUNCHD_SOCKET=/s GUEST_LAUNCHD_SOCKET=/t __LAUNCHD_FD=3 GUEST___USE_SYSTEM_LAUNCHD=1 SUDO_COMMAND=x GUEST_GUEST_SUDO_COMMAND=y \
		perl -e 'alarm 60; exec @ARGV' "$DMAC" run --engines "$ENG" --prefix "$P" "$P/app/prefix_guest" "$P/private/etc/passwd" > "$S/real.out" 2> "$S/real.err"; rc=$?
	genv="$(sed -n 's/^env //p' "$S/real.out")"
	if [ "$rc" = 0 ] && [ "$(sed -n 's/^login //p' "$S/real.out")" = "$ME" ]; then ok "G: the guest runs in a fresh prefix (status 0) and reads the host's login name $ME from the passwd file there"
	else fail "G: guest in a fresh prefix: rc $rc, output '$(head -c 200 "$S/real.out")', $(head -c 300 "$S/real.err")"; fi
	[ -z "$(echo "$genv" | grep -E "^(GUEST_)*($NAMES)=")" ] && echo "$genv" | grep -qx 'LIBC_T=abc' && echo "$genv" | grep -qx 'MARK=kept' &&
		ok "G: the guest's environment has none of the four names, and has its other variables" || fail "G: guest environment: $(echo "$genv" | paste -sd' ' -)"
fi
case ",${REQUIRE:-}," in *,arm64,*) [ -z "${skipped:-}" ] || fail "arm64 is required but the G rows did not run" ;; esac

exit $bad

#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# dmac run --prefix, offline: recording stub engines at the real engine paths, a temporary HOME, everything under OUT/prefix_start.
# Rows marked G run the real arm64 engine from ENGINES and SKIP without it (a REQUIRE that names arm64 turns the skip into a FAIL).
# Env: DMAC (binary, default built by build.sh), DMAC_SRC (source of the variants some rows build), OUT, ENGINES, REQUIRE.
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
S="${OUT:-$REPO/build-macos/dmac}/prefix_start"
. "$REPO/src/startup/mldr/macos/host/host_arch.sh"
. "$HERE/wipe.sh"
MK="$REPO/src/startup/mldr/emu"
DMAC="${DMAC:-$(env -u OUT "$REPO/src/startup/mldr/macos/dmac/build.sh" | tail -1)}"
DMAC="$(cd "$(dirname "$DMAC")" && pwd -P)/$(basename "$DMAC")"
wipe_dir "$S" || exit 2
mkdir -p "$S" && S="$(cd "$S" && pwd -P)" || exit 2
G="$S/g"; E="$S/eng"; H="$S/users/me"; bad=0
mkdir -p "$G" "$E/dyld/out/test" "$E/fex" "$E/ppc/build" "$H"
# The stub engines record their argv and environment. The guest dyld is mapped by the launcher, so its stub is a Mach-O header.
stub() { printf '#!/bin/sh\nprintf "%%s\\n" "$0" "$@" > "$STUB_DIR/argv"\n/usr/bin/env > "$STUB_DIR/env"\nexit "${STUB_RC:-0}"\n' > "$1"; chmod +x "$1"; }
for p in "$E/dyld/out/test/launch" "$E/fex/fex_host" "$E/ppc/build/ppcg_host"; do stub "$p"; done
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
	env -i HOME="$H" PATH=/usr/bin:/bin STUB_DIR="$S" ${XENV[@]+"${XENV[@]}"} perl -e 'alarm 20; exec @ARGV' "$DMAC" run --engines "$E" "$@" > "$S/out" 2> "$GOERR"; rc=$?
}
# neg NAME CODE MSG ARGS...: a refusal: the status, and a message with the prefix dmac: that names MSG. ENGINES_DIR is the engine dir
# (the default is one with no engine, so that a refusal that failed to happen stops at the engine check, status 67, before anything is written)
neg() {
	local name="$1" code="$2" msg="$3"; shift 3
	local eng="${ENGINES_DIR:-$S/noeng}"
	env -i HOME="$H" PATH=/usr/bin:/bin perl -e 'alarm 20; exec @ARGV' "$DMAC" run --engines "$eng" "$@" > /dev/null 2> "$S/err"; rc=$?
	if [ "$rc" = 142 ]; then fail "$name hung: dmac gave no answer in 20 s"
	elif [ "$rc" = "$code" ] && grep -q "^dmac: .*$msg" "$S/err"; then ok "$name (exit $code)"; else fail "$name rc=$rc want $code msg '$msg': $(cat "$S/err")"; fi
}
# started NAME WANT_ARGV(|-joined, the engine name without its path): go ran, exit 0, the engine got exactly these arguments
started() {
	local name="$1" want="$2" got=""
	[ -f "$S/argv" ] && got="$(sed '1s|.*/||' "$S/argv" | paste -sd'|' -)"
	if [ "$rc" = 0 ] && [ "$got" = "$want" ]; then ok "$name"; else fail "$name (rc=$rc, argv '$got' want '$want'): $(cat "$GOERR")"; fi
}
fresh() { wipe_dir "$S/$1" && mkdir -p "$S/$1" && echo "$S/$1"; } # an empty folder of its own

# refusals: each gets the engine-less dir, so none of them can write, whatever the code does
mkdir -p "$S/users/mex" "$S/users/plain" "$H/inside"; : > "$S/afile"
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
neg "--prefix twice" 64 "--prefix given twice" --prefix "$S/users/plain" --prefix "$S/users/plain" "$N"
neg "--prefix and another --root" 64 "different folders" --prefix "$S/users/plain" --root "$S/users/mex" "$N"
neg "--prefix and a --root that is missing" 64 "different folders" --prefix "$S/users/plain" --root "$S/nope" "$N"
for g in "${EMULATED[@]}"; do neg "--prefix with a $g guest" 64 "--prefix is only accepted for a native" --prefix "$S/users/plain" "$G/$g"; done
# a start that is refused at the engine check writes nothing into the prefix (no engine: 67)
P="$(fresh p-noeng)"
ENGINES_DIR="$S/noeng" neg "a missing engine stops before the prefix is touched" 67 "not found" --prefix "$P" "$N"
[ -z "$(ls -A "$P")" ] && ok "a refused start leaves the prefix empty" || fail "a refused start wrote into the prefix: $(ls -A "$P")"

# accepted: the folder beside and the folder inside HOME start the engine, with the resolved folder as its --root
L="$E/dyld/out/test/dyld"
P="$S/users/mex"; go --prefix "$P" "$N" a; started "a folder beside HOME with the same first letters is accepted" "launch|--root|$P|$L|$N|a"
P="$H/inside"; go --prefix "$P" "$N"; started "a folder inside HOME is accepted" "launch|--root|$P|$L|$N"
P="$S/users/plain"; ln -s "$P" "$S/link-plain"
go --prefix "$S/link-plain" "$N"; started "the engine gets the resolved folder, not the link" "launch|--root|$P|$L|$N"
go --prefix "$P/../plain" "$N"; started "the engine gets the folder without dot-dot" "launch|--root|$P|$L|$N"
go --prefix "$P" --root "$P/." "$N"; started "--prefix and --root of the same folder" "launch|--root|$P|$L|$N"
go --vchroot --prefix "$P" "$N" x; started "--vchroot needs no --root next to --prefix" "launch|--root|$P|--vchroot|$L|$N|x"
go --prefix "$P" "$N" --prefix; started "an option after PROG is the guest's own" "launch|--root|$P|$L|$N|--prefix"

exit $bad

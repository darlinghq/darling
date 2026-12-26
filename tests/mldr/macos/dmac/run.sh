#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# dmac end to end: each guest runs through its engine directly and via `dmac run`; stdout, status, banner must match.
# Unbuilt engines SKIP loudly; REQUIRE (a comma list of arches) fails on a skip. Env: ENGINES, OUT, DMAC, REQUIRE.
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
ENG="${ENGINES:-$REPO/build-macos}"
OUT="${OUT:-$REPO/build-macos/dmac}/e2e"
. "$HERE/host_engines.sh"
EMU="$REPO/src/startup/mldr/emu"
DMAC="${DMAC:-$("$REPO/src/startup/mldr/macos/dmac/build.sh" | tail -1)}"
mkdir -p "$OUT"
LAUNCH="$ENG/dyld/out/test/launch"; DYLD="$ENG/dyld/out/test/dyld"; AHELLO="$ENG/dyld/out/test/hello"
FEX="$ENG/fex/fex_host"; PPC="$ENG/ppc/build/ppcg_host"
bad=0; skipped=()
lim() { perl -e 'alarm 30; exec @ARGV' -- "$@"; }
banner() { grep -E '(fex_host|ppcg_host): host arch=' "$1" | head -1; }

skip() { echo "SKIP $1: $2"; skipped+=("$1"); }
# row ARCH NAME WANT_STDOUT WANT_RC GUEST [ARGS] -- DIRECT_ENGINE_CMD...: direct run, then dmac run with the same guest and args
row() {
	local arch="$1" name="$2" want="$3" wrc="$4" guest="$5"; shift 5
	local gargs=(); while [ "$1" != -- ]; do gargs+=("$1"); shift; done; shift
	local rc1 rc2 d="$OUT/$arch.$name"
	lim "$@" "$guest" ${gargs[@]+"${gargs[@]}"} > "$d.d.out" 2> "$d.d.err"; rc1=$?
	lim "$DMAC" run --engines "$ENG" "$guest" ${gargs[@]+"${gargs[@]}"} > "$d.m.out" 2> "$d.m.err"; rc2=$?
	if [ "$rc1" = "$wrc" ] && [ "$rc2" = "$wrc" ] && [ "$(cat "$d.d.out")" = "$want" ] && cmp -s "$d.d.out" "$d.m.out" \
		&& [ "$(banner "$d.d.err")" = "$(banner "$d.m.err")" ]; then
		echo "ok: $arch $name (direct and dmac: status $wrc, stdout '$want', banner '$(banner "$d.m.err")')"
	else
		echo "FAIL: $arch $name direct rc=$rc1 dmac rc=$rc2 want $wrc '$want'; direct out '$(head -c 80 "$d.d.out")' dmac out '$(head -c 80 "$d.m.out")'"; tail -3 "$d.m.err"; bad=1
	fi
}

# arm64: the clang-built, rewritten, signed hello that dyld-port/run.sh leaves next to launch and dyld
if why="$(no_engine arm64)"; then skip arm64 "$why"
elif [ -x "$LAUNCH" ] && [ -f "$DYLD" ] && [ -f "$AHELLO" ]; then
	row arm64 hello "hello from dyld" 0 "$AHELLO" -- "$LAUNCH" "$DYLD"
	row arm64 exit7 "hello from dyld" 7 "$AHELLO" 7 -- "$LAUNCH" "$DYLD"
	row arm64 exit3 "hello from dyld" 3 "$AHELLO" 3 -- "$LAUNCH" "$DYLD"
else skip arm64 "src/startup/mldr/macos/dyld-port/run.sh"; fi

# x86_64 and i386 through fex_host (an x86_64 host runs x86_64 guests natively, which needs an x86_64 guest dyld)
if [ "$HOST_ARCH" = x86_64 ]; then skip x86_64 "no x86_64 guest dyld is built yet"; skip i386 "$(no_engine i386)"
elif [ -x "$FEX" ]; then
	G="$OUT/g"; mkdir -p "$G"
	for f in x86_64 i386; do
		python3 -I "$EMU/fex/macos/mkguest.py" "$G/$f" --format "$f"
		row "$f" hello "hello $f" 0 "$G/$f" -- "$FEX" --mode "$f"
	done
	# the x86_64 Mach-O builder has only the hello mode; the status path is the one fex_host code for both
	python3 -I "$EMU/fex/macos/mkguest.py" "$G/i386-exit3" --format i386 --mode exit3
	row i386 exit3 "" 3 "$G/i386-exit3" -- "$FEX" --mode i386
	python3 -I "$EMU/fex/macos/mkguest.py" "$G/fat" --format fat
	row x86_64 fat-picks-x86_64 "hello x86_64" 0 "$G/fat" -- "$FEX" --mode x86_64
	lim "$DMAC" run --engines "$ENG" "$G/x86_64" > /dev/null 2> "$OUT/rosetta.err"
	grep -q 'rosetta_translated=0' "$OUT/rosetta.err" && echo "ok: x86_64 rosetta_translated=0" || { echo "FAIL: x86_64 banner lacks rosetta_translated=0"; bad=1; }
else skip x86_64 "BUILD_ONLY=1 src/startup/mldr/emu/fex/macos/run.sh"; skip i386 "BUILD_ONLY=1 src/startup/mldr/emu/fex/macos/run.sh"; fi

# ppc through ppcg_host (the hello from emu/ppc/macos/mkguest.py; whether ppcg_host runs it is what this row finds out)
if [ -x "$PPC" ]; then
	G="$OUT/g"; mkdir -p "$G"
	python3 -I "$EMU/ppc/macos/mkguest.py" "$G/ppc"
	python3 -I "$EMU/ppc/macos/mkguest.py" "$G/ppc-exit3" --mode exit3
	row ppc hello "hello ppc" 0 "$G/ppc" -- "$PPC"
	row ppc exit3 "" 3 "$G/ppc-exit3" -- "$PPC"
else skip ppc "PPC_EXTRA_TARGETS=ppcg_host BUILD_ONLY=1 src/startup/mldr/emu/ppc/macos/run.sh"; fi

# A fat file with no runnable slice must start no engine: no banner, status 65, dmac: prefix
python3 -I - "$OUT/norun" <<'PY'
import struct, sys
b = struct.pack(">II", 0xcafebabe, 2) + struct.pack(">5I", 6, 0, 0x1000, 28, 12) + struct.pack(">5I", 0x01000012, 0, 0x2000, 32, 12)
open(sys.argv[1], "wb").write(b.ljust(0x2020, b"\0"))
PY
"$DMAC" run --engines "$ENG" "$OUT/norun" > /dev/null 2> "$OUT/norun.err"; rc=$?
if [ "$rc" = 65 ] && grep -q '^dmac: ' "$OUT/norun.err" && [ -z "$(banner "$OUT/norun.err")" ]; then echo "ok: fat with no runnable slice starts no engine (65)"; else echo "FAIL: no-runnable fat rc=$rc"; bad=1; fi

if [ "${#skipped[@]}" -gt 0 ]; then echo "SKIPPED: ${skipped[*]}"; else echo "SKIPPED: none"; fi
for a in ${skipped[@]+"${skipped[@]}"}; do case ",${REQUIRE:-}," in *",$a,"*) echo "FAIL: $a is required but its engine is not built"; bad=1;; esac; done
exit $bad

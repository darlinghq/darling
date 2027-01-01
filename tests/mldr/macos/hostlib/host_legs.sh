#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# H12: builds and runs every host-side hostlib unit test (hl_host_test, hl_flat_test, hl_flat_bind_test,
# hl_flat_abi_test, hl_pin_test, hl_dh_bind_test (the libdarlinghost table), hl_bind_test (also with th_add renamed away), winalloc_test, the gen check) once per host arch: the native one, then x86_64 under Rosetta
# 2 (`arch -x86_64`) when the host is arm64. The Rosetta leg FAILS LOUDLY when Rosetta is absent; HOST_LEGS=native runs
# the native leg alone (an explicit choice, announced). Builds go in a mktemp dir that is removed on exit.
# H12's proof: each leg's output, with the arch name stripped, must be identical across legs (same checks, same counts).
# stub_check.sh (the stub generator proof) runs when LD64 names an existing cctools-port ld64, and says so when it is skipped.
# Env: HOST_LEGS=native|all (default all), TSAN=1 builds hl_host_race with -fsanitize=thread, KEEP=1 keeps the scratch
# dir, SRC_ROOT (default: this repo, for probes), LD64 (see stub_check.sh).
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="${SRC_ROOT:-$(cd "$HERE/../../../.." && pwd)}"
. "$ROOT/src/startup/mldr/macos/host/host_arch.sh"
MH="$ROOT/src/startup/mldr/macos"
HL="$MH/hostlib"
T="$ROOT/tests/mldr/macos"
D="$(mktemp -d "${TMPDIR:-/tmp}/hostlegs.XXXXXX")"
[ "${KEEP:-0}" = 1 ] || trap 'rm -rf "$D"' EXIT

case "${HOST_LEGS:-all}" in
native|all) ;;
*) echo "FAIL: HOST_LEGS=${HOST_LEGS} is not native or all" >&2; exit 2 ;;
esac
legs=("$HOST_ARCH")
if [ "${HOST_LEGS:-all}" = native ]; then
	echo "host_legs: HOST_LEGS=native: only the $HOST_ARCH leg runs; the other host arch is NOT covered"
elif [ "$HOST_ARCH" != x86_64 ]; then # an Apple silicon host: the x86_64 leg is the Rosetta one
	# fail loud: a missing Rosetta is a failure of the suite, not a skipped leg
	if ! arch -x86_64 /usr/bin/true > /dev/null 2>&1; then
		echo "FAIL: Rosetta 2 is absent (arch -x86_64 cannot run): install it or set HOST_LEGS=native to say the x86_64 leg is skipped on purpose" >&2
		exit 3
	fi
	legs+=(x86_64)
fi

CF=(-O2 -Wall -Wextra -Werror -DHL_TEST)
TS=()
[ "${TSAN:-0}" != 1 ] || TS=(-fsanitize=thread)
leg() { # leg ARCH: build with -arch ARCH, run with `arch -ARCH` when ARCH is not the machine's own
	local a="$1" o="$D/$1" run=()
	mkdir -p "$o"
	[ "$a" = "$HOST_ARCH" ] || run=(arch -"$a")
	cc -arch "$a" "${CF[@]}" -dynamiclib -o "$o/libtrivial.dylib" "$T/hostlib/trivial.c"
	cc -arch "$a" "${CF[@]}" -Wno-missing-field-initializers -c -o "$o/g.o" "$T/hostlib/gen/trivial.c"
	cc -arch "$a" "${CF[@]}" -c -o "$o/hl_flat.o" "$HL/hl_flat.c"
	cc -arch "$a" "${CF[@]}" -c -o "$o/hl_abi.o" "$HL/hl_abi.c"
	cc -arch "$a" "${CF[@]}" -c -o "$o/hl_host.o" "$HL/hl_host.c"
	cc -arch "$a" "${CF[@]}" -DHL_BRIDGE_TEST -c -o "$o/hl_bind.o" "$HL/hl_bind.c"
	cc -arch "$a" "${CF[@]}" -c -o "$o/hl_bind_prod.o" "$HL/hl_bind.c" # no flag: a NULL resolve is refused
	local lib=("$o/g.o" "$o/hl_flat.o" "$o/hl_abi.o" "$o/hl_host.o")
	local tlib=("${lib[@]}")
	if [ "${TSAN:-0}" = 1 ]; then # a second object set with TSan, so hl_host_race checks the library's own accesses
		local f
		for f in hl_flat hl_abi hl_host; do cc -arch "$a" "${CF[@]}" "${TS[@]}" -c -o "$o/ts_$f.o" "$HL/$f.c"; done
		nm "$o/ts_hl_host.o" | grep -q __tsan || { echo "FAIL: ts_hl_host.o has no tsan symbols" >&2; exit 1; }
		tlib=("$o/g.o" "$o/ts_hl_flat.o" "$o/ts_hl_abi.o" "$o/ts_hl_host.o")
	fi
	local t
	for t in hl_host_test hl_flat_test hl_flat_abi_test hl_flat_bind_test hl_host_race; do
		local ts=() lk=("${lib[@]}"); [ "$t" != hl_host_race ] || { ts=("${TS[@]+"${TS[@]}"}"); lk=("${tlib[@]}"); }
		cc -arch "$a" "${CF[@]}" "${ts[@]+"${ts[@]}"}" -o "$o/$t" "$T/hostlib/$t.c" "${lk[@]}"
		echo "== $a: $t"
		"${run[@]+"${run[@]}"}" "$o/$t" "$o/libtrivial.dylib"
	done
	cc -arch "$a" "${CF[@]}" -o "$o/hl_pin_test" "$T/hostlib/hl_pin_test.c"
	echo "== $a: hl_pin_test"
	"${run[@]+"${run[@]}"}" "$o/hl_pin_test"
	cc -arch "$a" "${CF[@]}" -Wno-missing-field-initializers -I"$ROOT/src/desktop-integration/darlinghost/include" -o "$o/hl_dh_bind_test" \
		"$T/hostlib/hl_dh_bind_test.c" "$ROOT/src/startup/mldr/emu/hostlib/gen/libdarlinghost.c" "$HL/hl_flat.c" "$HL/hl_abi.c" "$HL/hl_host.c"
	echo "== $a: hl_dh_bind_test"
	"${run[@]+"${run[@]}"}" "$o/hl_dh_bind_test"
	# hl_bind_test links the provider as a plain object (dlsym(RTLD_MAIN_ONLY) finds it); "gone" has th_add renamed away
	cc -arch "$a" "${CF[@]}" -c -o "$o/trivial.o" "$T/hostlib/trivial.c"
	cc -arch "$a" "${CF[@]}" -Dth_add=th_add_gone -c -o "$o/trivial_gone.o" "$T/hostlib/trivial.c"
	local v
	for v in "" _gone _prod; do
		local ho="$o/hl_bind.o" to="$o/trivial.o"
		[ "$v" != _gone ] || to="$o/trivial_gone.o"
		[ "$v" != _prod ] || ho="$o/hl_bind_prod.o"
		cc -arch "$a" "${CF[@]}" -DHL_BRIDGE_TEST -o "$o/hl_bind_test$v" "$T/hostlib/hl_bind_test.c" "${lib[@]}" "$ho" "$to"
		echo "== $a: hl_bind_test$v"
		"${run[@]+"${run[@]}"}" "$o/hl_bind_test$v" ${v:+${v#_}}
	done
	cc -arch "$a" "${CF[@]}" -I"$MH" -o "$o/winalloc_test" "$T/winalloc_test.c" "$MH/winalloc.c"
	echo "== $a: winalloc_test"
	"${run[@]+"${run[@]}"}" "$o/winalloc_test"
}
python3 -I "$T/hostlib/hostlib_gen_check.py" libdarlinghost --model
for a in "${legs[@]}"; do leg "$a" 2>&1 | tee "$D/out_$a.txt"; [ "${PIPESTATUS[0]}" = 0 ] || exit 1; done
if [ "${#legs[@]}" -gt 1 ]; then # the same checks on every host arch
	for a in "${legs[@]}"; do sed "s/$a/ARCH/g" "$D/out_$a.txt" > "$D/norm_$a.txt"; done
	for a in "${legs[@]:1}"; do
		diff "$D/norm_${legs[0]}.txt" "$D/norm_$a.txt" || { echo "FAIL: the $a leg differs from the ${legs[0]} leg" >&2; exit 1; }
	done
	echo "host_legs: legs ${legs[*]} print identical results"
fi
if [ -n "${LD64:-}" ] && [ -x "$LD64" ]; then
	echo "== stub_check"; OUT="$D/stub" bash "$T/hostlib/stub_check.sh"
elif [ -x "$ROOT/build-macos/toolchain/prefix/bin/powerpc-apple-darwin8-ld" ]; then
	echo "== stub_check"; OUT="$D/stub" bash "$T/hostlib/stub_check.sh"
else
	echo "host_legs: SKIPPED stub_check.sh: no cctools-port ld64 (set LD64 or run tests/mldr/macos/probes/toolchain/run.sh)"
fi
echo "== gen check"
python3 -I "$T/hostlib/hostlib_gen_check.py" trivial
OUT="$D/gencheck" bash "$T/hostlib/gen_check_test.sh"
echo "== m68k_bridge model"
# The header is the classic lane's (emu/m68k/macos/m68k_bridge_flat.h). M68K_BRIDGE_INC names its folder until the branches are joined.
if [ -n "${M68K_BRIDGE_INC:-}" ] || [ -f "$ROOT/src/startup/mldr/emu/m68k/macos/m68k_bridge_flat.h" ]; then
	python3 -I "$T/hostlib/hostlib_gen_check.py" m68k_bridge --model
else
	echo "host_legs: SKIPPED the m68k_bridge model check: no m68k_bridge_flat.h in the tree and M68K_BRIDGE_INC is not set"
fi
echo "== libdarlinghost model and table"
OUT="$D/dhdump" bash "$T/hostlib/dump_check.sh"
echo "host_legs: ok (${legs[*]})"

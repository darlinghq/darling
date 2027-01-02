#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# H1 proof: the stub generator's output assembles and links for i386, x86_64 and ppc, exports exactly the functions of
# hl_dump plus ___dh_abi_hash (in __DATA,__data), and the checked-in gen table is current.
# Env: OUT (scratch dir), LD64 (the cctools-port ld64 that tests/mldr/macos/probes/toolchain/run.sh builds, as in
# i386guest/run.sh; default build-macos/toolchain/prefix/bin/powerpc-apple-darwin8-ld). Its sibling -as and -nm are used.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
MH="$REPO/src/startup/mldr/macos/hostlib"
OUT="${OUT:-$REPO/build-macos/hostlib}"
LD64="${LD64:-$REPO/build-macos/toolchain/prefix/bin/powerpc-apple-darwin8-ld}"
[ -x "$LD64" ] || { echo "FAIL: no cctools-port ld64 at $LD64 (run tests/mldr/macos/probes/toolchain/run.sh or set LD64)"; exit 2; }
T="${LD64%-ld}"
mkdir -p "$OUT"
fail() { echo "FAIL: $*"; exit 4; }

clang -Wall -Werror -DHL_LIB=trivial -DHL_LIB_INDEX=HL_LIB_TEST_TRIVIAL "$MH/hl_dump.c" "$HERE/gen/trivial.c" -o "$OUT/hl_dump"
"$OUT/hl_dump" > "$OUT/dump.txt"
want="$(awk '$1 == "func" { print "_" $3 }' "$OUT/dump.txt" | sort | tr '\n' ' ')___dh_abi_hash "
for a in i386 x86_64 ppc; do
	python3 -I "$MH/hostlib-stubgen.py" "$a" "$OUT/dump.txt" > "$OUT/stub_$a.s"
	if [ "$a" = ppc ]; then
		"$T-as" -arch ppc -o "$OUT/stub_$a.o" "$OUT/stub_$a.s"
		"$LD64" -arch ppc -dylib -macosx_version_min 10.5 -install_name /usr/lib/libdarlinghost.dylib -o "$OUT/libstub_$a.dylib" "$OUT/stub_$a.o"
		lc="$(otool -l "$OUT/libstub_$a.dylib")"
		printf '%s\n' "$lc" | grep -q 'cmd LC_DYLD_INFO' && fail "$a: 10.5 stub unexpectedly contains LC_DYLD_INFO"
		printf '%s\n' "$lc" | grep -q 'version 10.5$' || fail "$a: stub is not LC_VERSION_MIN_MACOSX 10.5"
	else
		clang -target "$a-apple-macos10.6" -c "$OUT/stub_$a.s" -o "$OUT/stub_$a.o"
		"$LD64" -arch "$a" -dylib -macosx_version_min 10.6 -install_name /usr/lib/libdarlinghost.dylib -o "$OUT/libstub_$a.dylib" "$OUT/stub_$a.o"
		lc="$(otool -l "$OUT/libstub_$a.dylib")"
		printf '%s\n' "$lc" | grep -q 'cmd LC_DYLD_INFO_ONLY' || fail "$a: 10.6 stub lacks LC_DYLD_INFO_ONLY"
		printf '%s\n' "$lc" | grep -q 'version 10.6$' || fail "$a: stub is not LC_VERSION_MIN_MACOSX 10.6"
	fi
	got="$("$T-nm" -gU "$OUT/libstub_$a.dylib" | awk '{ print $3 }' | sort | tr '\n' ' ')"
	[ "$got" = "$(printf '%s' "$want" | tr ' ' '\n' | sort | tr '\n' ' ')" ] || fail "$a: exports differ from the dump: $got"
	"$T-nm" -m "$OUT/libstub_$a.dylib" | grep -q '(__DATA,__data) external ___dh_abi_hash' || fail "$a: ___dh_abi_hash is not in (__DATA,__data)"
	grep -q "0x4442e000" "$OUT/stub_$a.s" || fail "$a: the stub does not trap with its library's first number 0x4442e000"
	echo "ok: $a stub links, exports = dump + ___dh_abi_hash, traps from the library's base"
done

# stubgen refuses a manifest whose slots would drift
tail -n +2 "$OUT/dump.txt" > "$OUT/nohash.txt"
{ head -2 "$OUT/dump.txt"; echo "func 0 th_b"; echo "func 1 th_a"; } > "$OUT/unsorted.txt"
{ head -1 "$OUT/dump.txt"; head -1 "$OUT/dump.txt"; tail -n +2 "$OUT/dump.txt"; } > "$OUT/twohash.txt"
{ head -1 "$OUT/dump.txt"; tail -n +3 "$OUT/dump.txt"; } > "$OUT/nobase.txt"
{ head -1 "$OUT/dump.txt"; echo "base 0x44420123"; tail -n +3 "$OUT/dump.txt"; } > "$OUT/oddbase.txt"
{ head -1 "$OUT/dump.txt"; echo "base 0x44430000"; tail -n +3 "$OUT/dump.txt"; } > "$OUT/highbase.txt"
for bad in nohash unsorted twohash nobase oddbase highbase; do
	python3 -I "$MH/hostlib-stubgen.py" i386 "$OUT/$bad.txt" > /dev/null 2>&1 && fail "stubgen accepted $bad"
done
echo "ok: stubgen refuses a missing hash, a second hash, unsorted names, a missing base and a base that is not a library's start or is past the range"

python3 -I "$HERE/hostlib_gen_check.py" trivial

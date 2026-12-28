#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Tests _dyld_find_unwind_sections forwarding in the private libSystem with a mutation probe. Prints "unwind_sections PASS".
set -euo pipefail
exec 3>&2 # the kill check reports here: mutation runs redirect stderr
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/dyld/out}"
T="$OUT/test"
D="$OUT/unwind_sections"
LS="$REPO/src/startup/mldr/macos/libsystem"
export MUSL="${MUSL:-$REPO/build-macos/musl}"
[ -x "$T/launch" ] && [ -x "$T/dyld" ] || { echo "FAIL: $T/launch and $T/dyld are missing; run run.sh"; exit 2; }
limit() { perl -e 'alarm 20; exec @ARGV' -- "$@"; }
mkdir -p "$D/ls" "$D/root/usr/lib" "$D/root/app/lib" "$D/work" "$D/mut"
R="$(cd "$D/root" && pwd -P)"
sign() { codesign -s - -f "$@" 2> /dev/null; }
RES="$(clang -print-resource-dir)/include"
"$LS/build.sh" "$LS" "$D/ls"
[ "$(nm -gU "$D/ls/libSystem.B.dylib" | awk '{print $3}' | LC_ALL=C sort | tr '\n' ' ')" = "$(python3 -I "$LS/tbd_symbols.py" "$LS/libSystem.tbd" | LC_ALL=C sort | tr '\n' ' ')" ] || { echo "FAIL: dylib exports differ from libSystem.tbd"; exit 1; }
rm -f "$R/usr/lib/libSystem.B.dylib"; cp "$D/ls/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
printf 'int probe_fn(int x) { return x + 1; }\n' > "$D/probe_lib.c"
clang -arch arm64 -O2 -fexceptions -dynamiclib -nostdlib -install_name /app/lib/libunwind_probe.dylib -Wl,-no_fixup_chains -L"$D/ls" -lSystem "$D/probe_lib.c" -o "$R/app/lib/libunwind_probe.dylib"
clang -arch arm64 -O2 -fexceptions -Wall -Wextra -nostdinc -isystem "$LS/libc/include" -isystem "$RES" -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -L"$D/ls" -lSystem "$HERE/unwind_sections_main.c" -o "$R/app/unwind_sections_main"
printf '#include <mach-o/dyld.h>\nstruct dyld_unwind_sections { int ok; };\n' | clang++ -arch arm64 -std=c++17 -fsyntax-only -nostdinc -nostdinc++ -isystem "$LS/libc/include" -isystem "$RES" -x c++ -
sign "$R/app/lib/libunwind_probe.dylib" "$R/app/unwind_sections_main"

WANT="main 1/1/1 lib 1/1/1 zero 0"
check_one() {
	local root="$1" rc=0
	(cd "$D/work" && limit env -i "$T/launch" --root "$root" "$T/dyld" "$root/app/unwind_sections_main" /app/lib/libunwind_probe.dylib < /dev/null > "$D/ours.out" 2> "$D/ours.err") || rc=$?
	[ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict" >&3; exit 6; }
	[ "$rc" = 0 ] && [ "$(cat "$D/ours.out")" = "$WANT" ] || { echo "unwind_sections rc=$rc: $(tr '\n' '|' < "$D/ours.out") $(head -c 150 "$D/ours.err")"; return 1; }
}
check_one "$R" || { echo "FAIL: baseline unwind_sections"; exit 1; }
echo "ok: main, dlopen'd dylib, and address 0 match expectations"

M="$D/mut/forward_returns_false"
mkdir -p "$M/src" "$M/out" "$M/root/usr/lib" "$M/root/app/lib"
cp "$LS"/*.s "$LS"/*.c "$LS"/*.h "$LS"/*.tbd "$LS"/test_hooks.txt "$LS"/strip_dep.py "$LS"/tbd_symbols.py "$LS"/build.sh "$M/src/"
cp -R "$LS/libc/." "$M/src/libc/"
cp "$M/src/libsystem_dl.c" "$M/src/libsystem_dl.c.orig"
sed -i '' -e 's/_Bool r = ((_Bool (\*)(void \*, void \*))im_unwind_fn)(addr, info);/_Bool r = 0;/' "$M/src/libsystem_dl.c"
cmp -s "$M/src/libsystem_dl.c" "$M/src/libsystem_dl.c.orig" && { echo "FAIL: mutation changed nothing"; exit 1; }
"$M/src/build.sh" "$M/src" "$M/out"
rm -f "$M/root/usr/lib/libSystem.B.dylib"; cp "$M/out/libSystem.B.dylib" "$M/root/usr/lib/"
rm -rf "$M/root/app"; cp -R "$R/app/." "$M/root/app/"
if check_one "$(cd "$M/root" && pwd -P)" > "$D/mut/forward_returns_false.log" 2>&1; then echo "FAIL: mutation survived"; exit 1; fi
echo "ok: mutation 'forward_returns_false' is caught ($(head -1 "$D/mut/forward_returns_false.log" | cut -c1-110))"
echo "unwind_sections PASS"

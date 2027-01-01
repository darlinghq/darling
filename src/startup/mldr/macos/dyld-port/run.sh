#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds the guest dyld and runs a dependency-free guest through it under our launcher; prints PASS or FAIL.
# Env: OUT (build-macos/dyld/out), SKIP_BUILD=1, HDRS, JOBS (see build.sh), SKIP_MACH_STEP=1 (no guest under machsrv).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
. "$HERE/../host/host_arch.sh"
. "$HERE/launcher_imports.sh"
REPO="$(cd "$HERE/../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/dyld/out}"
. "$HERE/../libsystem/libc/shared_cache.sh"; refuse_shared "$OUT" "$OUT/test" # test is written even with SKIP_BUILD=1
SDK="$(xcrun --show-sdk-path)"
[ "${SKIP_BUILD:-0}" = 1 ] || "$HERE/build.sh"
T="$OUT/test"; mkdir -p "$T"
limit() { perl -e 'alarm 20; exec @ARGV' -- "$@"; } # a wedged guest fails the run, it never hangs it
cat > "$T/ent.plist" <<'PL'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>com.apple.security.get-task-allow</key><true/></dict></plist>
PL
MLDR="$REPO/src/startup/mldr/macos"
OUT="$T/launcher_imports" "$REPO/tests/mldr/macos/launcher_imports.sh"
CF=(-arch "$HOST_ARCH" -O2 -fno-stack-protector -ffreestanding -fno-builtin -I"$MLDR" -I"$REPO/src/startup/mldr")
clang "${CF[@]}" -c "$MLDR/macho_map.c" -o "$T/macho_map.o"
clang "${CF[@]}" -c "$MLDR/gmem.c" -o "$T/gmem.o"
clang "${CF[@]}" -c "$HERE/launch.c" -o "$T/launch.o"
[ -z "$(nm -u "$T/gmem.o")" ] && [ -z "$(nm -u "$T/macho_map.o" | grep -v _gmem_)" ] && IMPORTS="$(launcher_extra_imports "$T/launch.o")" && [ -z "$IMPORTS" ] ||
	{ echo "FAIL: launcher has undefined symbols: ${IMPORTS:-}"; nm -u "$T"/*.o; exit 5; }
clang -arch "$HOST_ARCH" -nostdlib -Wl,-e,_start -L"$SDK/usr/lib" -lSystem "$T/macho_map.o" "$T/gmem.o" "$T/launch.o" -o "$T/launch"
codesign -s - -f --entitlements "$T/ent.plist" "$T/launch"
clang -arch arm64 -O2 -ffreestanding -nostdlib -static -Wl,-e,_start -Wl,-headerpad,0x200 -Wl,-pagezero_size,0x4000 -Wl,-image_base,0x10000000000 \
	"$HERE/hello.c" -o "$T/hello"
python3 -I "$HERE/mkguest.py" "$T/hello"
codesign -s - -f "$T/hello"
copy_file "$OUT/dyld" "$T/dyld"; codesign -s - -f "$T/dyld"
run() { # status expected, args...: stdout in hello.out
	local want="$1" rc=0; shift
	limit "$T/launch" "$T/dyld" "$T/hello" "$@" > "$T/hello.out" 2> "$T/hello.err" || rc=$?
	[ "$rc" = "$want" ] && grep -qx "hello from dyld" "$T/hello.out" || { echo "FAIL rc=$rc want $want"; cat "$T/hello.out" "$T/hello.err"; exit 1; }
}
run 0
echo "ok: hello printed, status 0 through dyld's glue"
run 7 7
echo "ok: main's status 7 reaches exit (the glue ran)"
# dyld's own output proves it ran: DYLD_PRINT_STATISTICS is honoured only if dyld parsed the environment
GUEST_DYLD_PRINT_STATISTICS=1 limit "$T/launch" "$T/dyld" "$T/hello" > "$T/stat.out" 2>&1 || true
grep -q "Total pre-main time" "$T/stat.out" && echo "ok: dyld statistics printed" || { echo "FAIL: no dyld statistics"; cat "$T/stat.out"; exit 1; }
# dyld throws "image not found" for the missing inserted library and catches it: C++ exceptions work in the freestanding dyld
rc=0
GUEST_DYLD_INSERT_LIBRARIES=/nonexistent/x.dylib limit "$T/launch" "$T/dyld" "$T/hello" > "$T/throw.out" 2>&1 || rc=$?
grep -q "^dyld: warning: could not load inserted library '/nonexistent/x.dylib' .* because image not found" "$T/throw.out" &&
	grep -qx "hello from dyld" "$T/throw.out" && [ "$rc" = 0 ] &&
	echo "ok: a C++ exception thrown inside dyld was caught, and the program still ran" || { echo "FAIL: exception path rc=$rc"; cat "$T/throw.out"; exit 1; }
"$HERE/deps.sh"
"$HERE/lazy.sh"
"$HERE/libc.sh"
"$HERE/dl.sh"
"$HERE/tlv.sh"
"$HERE/threads.sh"
"$HERE/lock.sh"
"$HERE/pthread.sh"
"$HERE/libc_threads.sh"
# Real dyld + private libSystem started by machsrv. probes.sh skips it: its scratch tree has no Mach tests. No DYLD_* names here:
# macOS drops them on the way into /bin/bash. PREBUILT_DYLD_DIR comes before OUT: the second assignment sees the first.
if [ "${SKIP_MACH_STEP:-0}" = 1 ]; then echo "skipped: guest under machsrv"; else PREBUILT_DYLD_DIR="$OUT" OUT="$OUT/mach" MACH_DYLD_ONLY=1 "$REPO/tests/mldr/macos/mach_m3.sh"; fi
[ "${SKIP_MACH_STEP:-0}" = 1 ] && echo "PASS (without the machsrv step)" || echo PASS

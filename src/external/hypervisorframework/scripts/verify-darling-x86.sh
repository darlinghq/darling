#!/bin/bash
# Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
#
# verify-darling-x86.sh — build the x86_64 Hypervisor.framework slice for
# Darling (x86_64-apple-darwin20) and run the x86_64 test suite inside a
# Darling container, against the host's real /dev/kvm.
#
# Unlike tests/Makefile (which builds the Linux libHypervisor.so), this builds
# the framework as a Mach-O dylib with __linux__ defined, installs it into a
# Darling system root's System/Library/Frameworks, and executes a Mach-O test
# binary through `darling shell`. That is the real consumer shape: a macOS
# process calling hv_*, with the framework's open/ioctl/mmap reaching the
# Linux host's /dev/kvm through Darling.
#
# Requirements:
#   - a Darling tree already built for x86_64 (DARLING_ARCHS includes x86_64):
#     $DARLING_ROOT/build-cross containing the cctools ld64, crt1, libSystem
#     and its link.txt (the system dylib mappings are taken from it);
#   - a writable Darling system root (the CMake install tree, e.g. a prefix
#     with bin/darling and libexec/darling/System/Library/Frameworks);
#   - access to /dev/kvm on the host (run it on the host, not in a sandbox
#     that hides the device).
#
# Usage:
#   scripts/verify-darling-x86.sh [--darling-root DIR] [--build-dir DIR]
#                                 [--sysroot DIR] [--prefix DIR]
#
# Defaults:
#   --darling-root  two levels above this repository (the Darling checkout)
#   --build-dir     $DARLING_ROOT/build-cross
#   --sysroot       $DARLING_ROOT/.plan/xc26-full (a CMake install tree)
#   --prefix        $DARLING_ROOT/.plan/hv-prefix (created fresh per run)
#
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DARLING_ROOT="$(cd "$ROOT/../.." && pwd)"
BUILD_DIR=""
SYSROOT=""
PREFIX=""

while [ $# -gt 0 ]; do
	case "$1" in
		--darling-root) DARLING_ROOT="$2"; shift 2 ;;
		--build-dir)    BUILD_DIR="$2"; shift 2 ;;
		--sysroot)      SYSROOT="$2"; shift 2 ;;
		--prefix)       PREFIX="$2"; shift 2 ;;
		-h|--help)      sed -n '2,40p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
		*) echo "unknown argument: $1" >&2; exit 2 ;;
	esac
done

BUILD_DIR="${BUILD_DIR:-$DARLING_ROOT/build-cross}"
SYSROOT="${SYSROOT:-$DARLING_ROOT/.plan/xc26-full}"
PREFIX="${PREFIX:-$DARLING_ROOT/.plan/hv-prefix}"
HV="$ROOT/Hypervisor"
OUT="$ROOT/build/darling-x86"

TARGET=x86_64-apple-darwin20
CC="${CC:-clang}"
LD64="$BUILD_DIR/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld"
AS="$BUILD_DIR/src/external/cctools-port/cctools/misc"
LIBSYSTEM="$BUILD_DIR/src/external/libsystem/libSystem.B.dylib"
CRT="$BUILD_DIR/src/external/csu/CMakeFiles/crt1.10.6.dir/start.S.o"
LAUNCHER="$SYSROOT/bin/darling"

for f in "$CC" "$LD64" "$LIBSYSTEM" "$CRT" "$LAUNCHER"; do
	if [ ! -e "$f" ] && ! command -v "$f" >/dev/null 2>&1; then
		echo "error: missing $f (pass --build-dir/--sysroot, or build Darling for x86_64 first)" >&2
		exit 1
	fi
done

SDK="$DARLING_ROOT/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk"
BSDK="$BUILD_DIR/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk"
DEFS="-DDARLING -DDARWIN -DPLATFORM_MacOSX -DTARGET_OS_MAC=1 -D_DARWIN_C_SOURCE -D_LIBC_NO_FEATURE_VERIFICATION -D_POSIX_C_SOURCE -D__DYNAMIC__ -D__MACH__ -D__linux__"
INC="-I$ROOT -I$HV -I$ROOT/vendor/linux-uapi -I$BUILD_DIR/src/include -I$DARLING_ROOT/src/include -I$DARLING_ROOT/basic-headers -I$SDK/usr/include -I$BSDK/usr/include -I$DARLING_ROOT/framework-include -I$DARLING_ROOT/framework-private-include -I$DARLING_ROOT/src/external/lkm/include -I$DARLING_ROOT/src/libDiagnosticMessagesClient/include -I$DARLING_ROOT/src/libMobileGestalt/include -I$DARLING_ROOT/src/lib/include -I$SDK/usr/include/libxml2 -I$BSDK/usr/include/libxml2"
CFLAGS="-target $TARGET -mmacosx-version-min=11.0 -O2 -g -fPIC -fvisibility=hidden -Wno-nullability-completeness -Wno-deprecated-declarations -Wno-availability -Wno-expansion-to-defined -Wno-elaborated-enum-base -Wno-undef-prefix -Wno-error=implicit-function-declaration -Wno-error=implicit-int -Wno-error=int-conversion -Wno-error=incompatible-function-pointer-types -Wno-error=incompatible-pointer-types -Wno-macro-redefined -B $AS"

# The system dylib mappings (-dylib_file entries) are large and come from
# Darling's own link rules; reuse the ones in a built link.txt.
LINK_TXT="$(grep -rl -- '-Wl,-dylib_file,/usr/lib/libSystem.B.dylib:' "$BUILD_DIR/src" "$BUILD_DIR/tests" --include=link.txt 2>/dev/null | head -1)"
if [ -z "$LINK_TXT" ]; then
	echo "error: no Darling link.txt with system dylib mappings found under $BUILD_DIR" >&2
	exit 1
fi

mkdir -p "$OUT"
python3 - "$LINK_TXT" "$OUT/syslibs.args" <<'PY'
import shlex, sys
tokens = shlex.split(open(sys.argv[1]).read())
seen = set()
out = []
for t in tokens:
    if t.startswith("-Wl,-dylib_file,") or t.startswith("-Wl,-rpath-link,"):
        if t not in seen:
            seen.add(t)
            out.append(t)
open(sys.argv[2], "w").write("\n".join(out) + "\n")
PY
SYSARGS="@$OUT/syslibs.args"

echo "== compiling the x86_64 slice for $TARGET (__linux__)"
for f in hv_core hv_gic hv_x86_core hv_backend_linux hv_backend_linux_x86 hv_backend_macos; do
	$CC $CFLAGS $DEFS $INC -c "$HV/$f.c" -o "$OUT/$f.o" || exit 1
	printf "   %-24s %s bytes\n" "$f" "$(stat -c%s "$OUT/$f.o")"
done

echo "== linking Hypervisor.framework (Mach-O dylib)"
$CC -target $TARGET -mmacosx-version-min=11.0 -arch x86_64 -nostdlib -fuse-ld="$LD64" \
	-dynamiclib \
	-Wl,-dylib_install_name,/System/Library/Frameworks/Hypervisor.framework/Versions/A/Hypervisor \
	-Wl,-compatibility_version,1.0.0 -Wl,-current_version,1.0.0 \
	"$SYSARGS" \
	"$OUT"/hv_core.o "$OUT"/hv_gic.o "$OUT"/hv_x86_core.o \
	"$OUT"/hv_backend_linux.o "$OUT"/hv_backend_linux_x86.o "$OUT"/hv_backend_macos.o \
	"$LIBSYSTEM" -o "$OUT/Hypervisor" || exit 1
file "$OUT/Hypervisor"

echo "== building the Mach-O test binary"
$CC $CFLAGS $DEFS $INC -Itests -c "$ROOT/tests/test_hypervisor_x86.c" -o "$OUT/test_hypervisor_x86.o" || exit 1
$CC -target $TARGET -mmacosx-version-min=11.0 -arch x86_64 -nostdlib -fuse-ld="$LD64" \
	"$SYSARGS" \
	-Wl,-dylib_file,/System/Library/Frameworks/Hypervisor.framework/Versions/A/Hypervisor:"$OUT/Hypervisor" \
	"$CRT" "$OUT/test_hypervisor_x86.o" "$OUT/Hypervisor" \
	"$LIBSYSTEM" -o "$OUT/hvtest" || exit 1
file "$OUT/hvtest"

echo "== installing into $SYSROOT/libexec/darling/System/Library/Frameworks"
FW="$SYSROOT/libexec/darling/System/Library/Frameworks/Hypervisor.framework"
rm -rf "$FW"
mkdir -p "$FW/Versions/A/Resources" "$FW/Versions/A/Headers"
cp "$OUT/Hypervisor" "$FW/Versions/A/Hypervisor"
cp "$HV"/*.h "$FW/Versions/A/Headers/"
cat > "$FW/Versions/A/Resources/Info.plist" <<'EOF'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleDevelopmentRegion</key><string>en</string>
    <key>CFBundleExecutable</key><string>Hypervisor</string>
    <key>CFBundleIdentifier</key><string>com.apple.Hypervisor</string>
    <key>CFBundleInfoDictionaryVersion</key><string>6.0</string>
    <key>CFBundleName</key><string>Hypervisor</string>
    <key>CFBundlePackageType</key><string>FMWK</string>
    <key>CFBundleShortVersionString</key><string>1.0</string>
    <key>CFBundleVersion</key><string>1</string>
</dict>
</plist>
EOF
ln -sfn A "$FW/Versions/Current"
ln -sfn Versions/Current/Hypervisor "$FW/Hypervisor"
ln -sfn Versions/Current/Headers "$FW/Headers"
ln -sfn Versions/Current/Resources "$FW/Resources"

echo "== running the suite inside Darling (DPREFIX=$PREFIX)"
rm -rf "$PREFIX"
mkdir -p "$PREFIX"
( cd "$DARLING_ROOT" &&   HOME="${HOME:-$DARLING_ROOT}" DARLING_ROOTLESS=1 DPREFIX="$PREFIX" \
  timeout -k 2 "${DARLING_TEST_TIMEOUT:-180}" "$LAUNCHER" shell "/Volumes/SystemRoot$OUT/hvtest" )
status=$?

echo
if [ $status -eq 0 ]; then
	echo "RESULT: PASS (exit 0)"
else
	echo "RESULT: FAIL (exit $status)"
fi
exit $status

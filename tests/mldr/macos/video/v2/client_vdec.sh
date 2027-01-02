#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# End-to-end test of client/dh_client_vdec.c against the shipped dh-provider and guest libSystem.tbd check.
# Usage: client_vdec.sh [ARCH]   (default: HOST_ARCH from host_arch.sh). Prints "client_vdec OK".
set -euo pipefail

HERE=$(cd "$(dirname "$0")" && pwd)
DH=$HERE/../../../../../src/desktop-integration/darlinghost
. "$HERE/../../../../../src/startup/mldr/macos/host/host_arch.sh"
ARCH=${1:-$HOST_ARCH}
fail() { echo "client_vdec: $*" >&2; exit 1; }
run() { if [ "$ARCH" = "$HOST_ARCH" ]; then "$@"; else arch -"$ARCH" "$@"; fi; }

mkdir -p /tmp/claude
T=$(mktemp -d /tmp/claude/vdec-client.XXXXXX)
echo "client_vdec: work dir $T"
"$HERE/clips.sh" "$T/clips"

FW=(-framework AVFoundation -framework CoreMedia -framework CoreVideo -framework VideoToolbox -framework Foundation)
OBJC=(-arch "$ARCH" -fobjc-arc -O2 -Wall -Wextra -Werror -Wno-deprecated-declarations)
clang "${OBJC[@]}" -I"$HERE" "$HERE/vref_nv12.m" -o "$T/vref" "${FW[@]}"
for c in a c; do
	for fmt in 420v 420f BGRA; do
		run "$T/vref" reader "$fmt" "$T/clips/$c.mov" | cut -d' ' -f2- >"$T/$c.$fmt.ref"
	done
done

"$DH/tools/build_host.sh" "$ARCH" "$T/ship" >"$T/ship.log" 2>&1 || { cat "$T/ship.log"; fail "build_host failed"; }
"$DH/tools/build_client.sh" host "$ARCH" "$T/hostlib" >"$T/hostlib.log" 2>&1 || { cat "$T/hostlib.log"; fail "build_client host failed"; }
"$DH/tools/build_client.sh" guest "$T/guestlib" >"$T/guestlib.log" 2>&1 || { cat "$T/guestlib.log"; fail "build_client guest failed"; }

clang "${OBJC[@]}" -DDH_HOST_SIDE -I"$HERE" -I"$DH/include" -I"$DH/client" \
    "$HERE/vdec_client_test.m" "$T/hostlib/libdarlinghost_host.a" -o "$T/client_test" "${FW[@]}"
for c in a c; do run "$T/client_test" dump "$T/clips/$c.mov" "$T/$c.dump"; done

run perl -e 'alarm 120; exec @ARGV' "$T/ship/dh-run" --provider "$T/ship/dh-provider" -- \
    "$T/client_test" run "$T/a.dump" "$T/a.420v.ref" "$T/a.420f.ref" "$T/a.BGRA.ref" \
    "$T/c.dump" "$T/c.420v.ref" "$T/c.420f.ref" "$T/c.BGRA.ref"
echo "client_vdec OK"

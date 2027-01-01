#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# V2 rings leg: builds vdec_rings_test (vdec_rings.c against a guest written with dh_ring.h) per architecture and runs it plain and
# under ASan, and on the native arch under TSan. Usage: rings.sh [ARCH...] (default: this host's). VDEC_SRC points the build at a
# scratch copy of provider/vdec for the mutation probes.
set -euo pipefail

HERE=$(cd "$(dirname "$0")" && pwd)
DH=$HERE/../../../../../src/desktop-integration/darlinghost
VDEC_SRC=${VDEC_SRC:-$DH/provider/vdec}
. "$HERE/../../../../../src/startup/mldr/macos/host/host_arch.sh"
fail() { echo "v2 rings: $*" >&2; exit 1; }
ARCHES=("$@")
[ ${#ARCHES[@]} -gt 0 ] || ARCHES=("$HOST_ARCH")

T=$(mktemp -d "${TMPDIR:-/tmp}/v2rings.XXXXXX")
trap 'rm -rf "$T"' EXIT
cc() {
	clang -arch "$ARCH" -O1 -g -Wall -Wextra -Werror -Wno-unused-parameter -DDH_TEST_HOOKS -I"$DH/include" -I"$DH/provider" -I"$VDEC_SRC" \
	    -I"$HERE" "$@" "$HERE/vdec_rings_test.c" "$VDEC_SRC/vdec_rings.c" -framework CoreMedia -framework CoreFoundation
}
run() { if [ "$ARCH" = "$HOST_ARCH" ]; then "$@"; else arch -"$ARCH" "$@"; fi; }

for ARCH in "${ARCHES[@]}"; do
	cc -o "$T/rings" && cc -fsanitize=address -o "$T/rings_asan"
	run "$T/rings" || fail "$ARCH: rings test failed"
	run "$T/rings_asan" > /dev/null 2> "$T/asan.log" || { cat "$T/asan.log"; fail "$ARCH: rings test failed under ASan"; }
	if [ "$ARCH" = "$HOST_ARCH" ]; then
		cc -fsanitize=thread -o "$T/rings_tsan"
		"$T/rings_tsan" > /dev/null 2> "$T/tsan.log" || { cat "$T/tsan.log"; fail "rings test failed under TSan"; }
	fi
	echo "v2 rings $ARCH OK"
done

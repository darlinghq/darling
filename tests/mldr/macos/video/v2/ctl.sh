#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# V2 control-path leg: builds vdec_ctl_test (vdec_ctl.m, the engine, a fake core and fake rings) per architecture and runs it
# plain and under ASan, and on the native arch under TSan and `leaks`.
# Usage: ctl.sh CLIP [ARCH...] (default: this host's). VDEC_SRC points the build at a scratch copy for the mutation probes.
set -euo pipefail

HERE=$(cd "$(dirname "$0")" && pwd)
VDEC_SRC=${VDEC_SRC:-$HERE/../../../../../src/desktop-integration/darlinghost/provider/vdec}
. "$HERE/../../../../../src/startup/mldr/macos/host/host_arch.sh"
fail() { echo "v2 ctl: $*" >&2; exit 1; }
DH=$HERE/../../../../../src/desktop-integration/darlinghost
CLIP=${1:?usage: ctl.sh CLIP [ARCH...]}
shift
ARCHES=("$@")
[ ${#ARCHES[@]} -gt 0 ] || ARCHES=("$HOST_ARCH")

T=$(mktemp -d "${TMPDIR:-/tmp}/v2ctl.XXXXXX")
trap 'rm -rf "$T"' EXIT
SRC=("$HERE/vdec_ctl_test.m" "$VDEC_SRC/vdec_ctl.m" "$VDEC_SRC/vdec_engine.m" "$VDEC_SRC/vdec_deliver.m" "$VDEC_SRC/vdec_fmt.m"
    "$VDEC_SRC/vdec_avcc.c")
FW=(-framework AVFoundation -framework CoreMedia -framework CoreVideo -framework VideoToolbox -framework Foundation)
cc() {
	clang -arch "$ARCH" -fobjc-arc -O1 -g -Wno-deprecated-declarations -DDH_TEST_HOOKS -I"$DH/include" -I"$DH/provider" -I"$HERE" -I"$VDEC_SRC" "$@" \
	    "${SRC[@]}" "${FW[@]}"
}
run() { if [ "$ARCH" = "$HOST_ARCH" ]; then "$@"; else arch -"$ARCH" "$@"; fi; }

for ARCH in "${ARCHES[@]}"; do
	cc -Wall -Wextra -Werror -o "$T/ctl" && cc -fsanitize=address -o "$T/ctl_asan"
	run "$T/ctl" "$CLIP" || fail "$ARCH: ctl test failed"
	run "$T/ctl_asan" "$CLIP" >/dev/null 2>"$T/asan.log" || { cat "$T/asan.log"; fail "$ARCH: ctl test failed under ASan"; }
	if [ "$ARCH" = "$HOST_ARCH" ]; then
		cc -fsanitize=thread -o "$T/ctl_tsan"
		"$T/ctl_tsan" "$CLIP" >/dev/null 2>"$T/tsan.log" || { cat "$T/tsan.log"; fail "ctl test failed under TSan"; }
		leaks --atExit -- "$T/ctl" "$CLIP" >"$T/leaks.log" 2>&1 || true # read the whole output: grep -q would close the pipe early
		grep -q " 0 leaks for 0 total leaked bytes" "$T/leaks.log" || fail "ctl test leaks"
	fi
	echo "v2 ctl $ARCH OK"
done

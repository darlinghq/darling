#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# V2 control path behind the REAL channel core: builds vdec_core_test (vdec_ctl.m and the engine, provider/dh_channel.c, in-process
# rings) per architecture and runs it plain and under ASan. The core is built as the shipped provider builds it (-DDH_KIND_VDEC, no test
# kind, no DH_TEST_HOOKS), so the vdec kind is in its table only through the line in dh_channel.c; the shipped dh-provider is built by
# tools/build_host.sh and must carry the kind.
# Usage: core.sh [ARCH...] (default: this host's). VDEC_SRC and CHAN_SRC point the build at scratch copies for the mutation probes.
set -euo pipefail

HERE=$(cd "$(dirname "$0")" && pwd)
DH=$HERE/../../../../../src/desktop-integration/darlinghost
VDEC_SRC=${VDEC_SRC:-$DH/provider/vdec}
. "$HERE/../../../../../src/startup/mldr/macos/host/host_arch.sh"
fail() { echo "v2 core: $*" >&2; exit 1; }
ARCHES=("$@")
[ ${#ARCHES[@]} -gt 0 ] || ARCHES=("$HOST_ARCH")

T=$(mktemp -d "${TMPDIR:-/tmp}/v2core.XXXXXX")
trap 'rm -rf "$T"' EXIT
FW=(-framework AVFoundation -framework CoreMedia -framework CoreVideo -framework VideoToolbox -framework Foundation)
run() { if [ "$ARCH" = "$HOST_ARCH" ]; then "$@"; else arch -"$ARCH" "$@"; fi; }
build() { # build SAN...: objects with their own defines, then one link
	local san=("$@") f=(-arch "$ARCH" -fobjc-arc -O1 -g -Wno-deprecated-declarations ${san[@]+"${san[@]}"}
	    -I"$DH/include" -I"$DH/provider" -I"$HERE" -I"$VDEC_SRC")
	clang "${f[@]}" -Wall -Wextra -Werror -Wno-unused-parameter -DDH_KIND_VDEC -c "${CHAN_SRC:-$DH/provider/dh_channel.c}" -o "$T/chan.o" &&
	clang "${f[@]}" -Wall -Wextra -Werror -DVDEC_TEST_BELL_OK -c "$VDEC_SRC/vdec_ctl.m" -o "$T/ctl.o" &&
	clang "${f[@]}" -Wall -Wextra -Werror -Wno-unused-parameter "$HERE/vdec_core_test.m" "$T/chan.o" "$T/ctl.o" \
	    "$VDEC_SRC/vdec_engine.m" "$VDEC_SRC/vdec_deliver.m" "$VDEC_SRC/vdec_fmt.m" "$VDEC_SRC/vdec_avcc.c" "${FW[@]}" -o "$T/core"
}

for ARCH in "${ARCHES[@]}"; do
	"$DH/tools/build_host.sh" "$ARCH" "$T/ship" > "$T/ship.log" 2>&1 || { cat "$T/ship.log"; fail "$ARCH: the shipped provider does not build"; }
	nm "$T/ship/dh-provider" | grep -q ' _vdec_channel_ops$' || fail "$ARCH: the shipped provider has no vdec kind"
	build || fail "$ARCH: build"
	run "$T/core" || fail "$ARCH: core test failed"
	build -fsanitize=address || fail "$ARCH: build (ASan)"
	run "$T/core" > /dev/null 2> "$T/asan.log" || { cat "$T/asan.log"; fail "$ARCH: core test failed under ASan"; }
	echo "v2 core $ARCH OK"
done

#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds the loopback test for one arch and sanitizer: build.sh ARCH plain|asan|tsan OUT [SRCDIR]. SRCDIR holds copies of the
# loopback sources for the mutation probes (default: this directory).
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
ARCH=$1 SAN=$2 OUT=$3 SRC=${4:-$HERE}
DH=$HERE/../../../../../src/desktop-integration/darlinghost
VDEC=$DH/provider/vdec
FW=(-framework AVFoundation -framework CoreMedia -framework CoreVideo -framework VideoToolbox -framework Foundation)
case $SAN in
plain) S=(-O2) ;;
asan) S=(-g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all) ;;
tsan) S=(-g -O1 -fsanitize=thread) ;;
esac
clang -arch "$ARCH" -fobjc-arc "${S[@]}" -Wall -Wextra -Werror -Wno-deprecated-declarations -Wno-missing-field-initializers -I"$HERE" -I"$SRC" -I"$DH/include" -I"$VDEC" \
    "$HERE/loopback_test.m" "$SRC"/lb_io.c "$SRC"/lb_session.c "$SRC"/dh_vdec_loopback.c "$VDEC"/vdec_engine.m "$VDEC"/vdec_deliver.m \
    "$VDEC"/vdec_fmt.m "$VDEC"/vdec_avcc.c -o "$OUT" "${FW[@]}"

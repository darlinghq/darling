#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Mutant "slot reused too early" (the deliver thread takes a slot that is still held) must be reported by TSan itself. Control: with
# the slot copy left as memcpy, which TSan does not see with this Xcode, the same mutant is not reported. Usage: tsan_reuse.sh CLIP.mov
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
VDEC_SRC=${VDEC_SRC:-$HERE/../../../../../src/desktop-integration/darlinghost/provider/vdec}
CLIP=$1
T=$(mktemp -d "${TMPDIR:-/tmp}/tsanreuse.XXXXXX")
trap 'rm -rf "$T"' EXIT
FW=(-framework AVFoundation -framework CoreMedia -framework CoreVideo -framework VideoToolbox -framework Foundation)

races() { # name: sed expressions for vdec_deliver.m after the first argument; prints the number of reported races
	local name=$1
	shift
	mkdir "$T/$name"
	cp -R "$VDEC_SRC/." "$T/$name" # the contents: VDEC_SRC may be a symlink, and sed must not edit what it points to
	for e in "$@"; do sed -i.bak "$e" "$T/$name/vdec_deliver.m"; done
	rm -f "$T/$name/vdec_deliver.m.bak"
	cmp -s "$VDEC_SRC/vdec_deliver.m" "$T/$name/vdec_deliver.m" && { echo "tsan_reuse: $name changed nothing" >&2; exit 1; }
	clang -fobjc-arc -g -O1 -Wno-deprecated-declarations -fsanitize=thread -DDH_TEST_HOOKS -I"$HERE" -I"$T/$name" \
	    "$HERE/vdec_engine_test.m" "$T/$name"/vdec_{engine,deliver,fmt}.m "$T/$name/vdec_avcc.c" -o "$T/$name/e" "${FW[@]}" 2>"$T/$name/cc.log" ||
	    { tail -5 "$T/$name/cc.log" >&2; exit 1; }
	"$T/$name/e" self "$CLIP" >/dev/null 2>"$T/$name/err" || true
	grep -c 'WARNING: ThreadSanitizer: data race' "$T/$name/err" || true
}
REUSE='s/if (!e->held\[i\]) {/if (1) {/'
bytewise=$(races reuse "$REUSE")
control=$(races reuse_memcpy "$REUSE" 's/^#if __has_feature(thread_sanitizer)$/#if 0/')
[ "$bytewise" -gt 0 ] || { echo "tsan_reuse: TSan did not report the early slot reuse" >&2; exit 1; }
echo "tsan_reuse OK: early slot reuse reported $bytewise times; with memcpy $control (TSan does not see memcpy)"

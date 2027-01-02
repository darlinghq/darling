#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# End-to-end test: Darling VideoToolbox (VTSessions.c + vt_backend_darlinghost.c) + qt_mov_probe.c
# decoding real H.264 .mov clips over libdarlinghost into a real dh-provider window (DH_EV_PRESENT_DONE + optional dh_readback).
# Usage: vt_window.sh [ARCH]   (env: DH_VDEC_TREE, DH_WIN_TREE, EXTRA_CFLAGS). Prints "vt_window OK".
set -euo pipefail

HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../../../../.." && pwd)
DH_VDEC=${DH_VDEC_TREE:-$ROOT/src/desktop-integration/darlinghost}
DH_WIN=${DH_WIN_TREE:-$ROOT/src/desktop-integration/darlinghost}
V2=${V2_DIR:-$HERE/../v2}
if [ ! -f "$V2/clips.sh" ]; then V2="$DH_VDEC/../../../tests/mldr/macos/video/v2"; fi
. "$ROOT/src/startup/mldr/macos/host/host_arch.sh"
ARCH=${1:-$HOST_ARCH}
fail() { echo "vt_window: $*" >&2; exit 1; }
run() { if [ "$ARCH" = "$HOST_ARCH" ]; then "$@"; else arch -"$ARCH" "$@"; fi; }

mkdir -p /tmp/claude
T=$(mktemp -d /tmp/claude/vt-window.XXXXXX)
echo "vt_window: work dir $T (arch=$ARCH)"
"$V2/clips.sh" "$T/clips"

FW_REF=(-framework AVFoundation -framework CoreMedia -framework CoreVideo -framework VideoToolbox -framework Foundation)
OBJC=(-arch "$ARCH" -fobjc-arc -O2 -Wall -Wextra -Werror -Wno-deprecated-declarations)
clang "${OBJC[@]}" -I"$V2" "$V2/vref_nv12.m" -o "$T/vref" "${FW_REF[@]}"
for c in a c; do
	for fmt in 420v 420f BGRA; do
		run "$T/vref" reader "$fmt" "$T/clips/$c.mov" | cut -d' ' -f2- >"$T/$c.$fmt.ref"
	done
done

# Build combined dh-provider (window + vdec) and dh-run in $T without modifying any repo checkout.
mkdir -p "$T/comb/include" "$T/comb/provider/window" "$T/comb/provider/vdec" "$T/comb/client" "$T/comb/obj"
cp "$DH_VDEC/include/dh_vdec_proto.h" "$DH_WIN/include/"*.h "$T/comb/include/"
cp -R "$DH_WIN/provider/window/." "$T/comb/provider/window/"
cp -R "$DH_VDEC/provider/vdec/." "$T/comb/provider/vdec/"
cp "$DH_WIN/provider/"*.c "$DH_WIN/provider/"*.h "$T/comb/provider/"
cp "$DH_VDEC/client/dh_client_vdec.c" "$DH_WIN/client/"*.c "$DH_WIN/client/"*.h "$T/comb/client/"
python3 - "$T/comb/provider/dh_channel.c" "$T/comb/provider/vdec/vdec_ctl.m" "$T/comb/client/dh_client.c" <<'PY'
import sys
ch_p, vc_p, cl_p = sys.argv[1], sys.argv[2], sys.argv[3]
s = open(ch_p).read()
if "vdec_channel_ops" not in s:
    s = s.replace("#ifdef DH_ONSCREEN\n\t&dh_window_ops,\n#endif",
                  "#ifdef DH_ONSCREEN\n\t&dh_window_ops,\n#endif\n#ifdef DH_KIND_VDEC\n\t&vdec_channel_ops,\n#endif")
    s = s.replace("#ifdef DH_TEST_KIND\nextern const dh_channel_ops dh_test_kind",
                  "#ifdef DH_KIND_VDEC\nextern const dh_channel_ops vdec_channel_ops;\n#endif\n#ifdef DH_TEST_KIND\nextern const dh_channel_ops dh_test_kind")
open(ch_p, "w").write(s)
v = open(vc_p).read()
if "DH_MSG_VDEC_DESTROY,\n\tvdec_schema," in v:
    v = v.replace("DH_MSG_VDEC_DESTROY,\n\tvdec_schema,", "DH_MSG_VDEC_DESTROY,\n\t0, 0,\n\tvdec_schema,")
    open(vc_p, "w").write(v)
cl = open(cl_p).read()
cl_new = "".join(ln for ln in cl.splitlines(True) if not ln.startswith("int32_t dh_vdec_"))
if cl_new != cl:
    open(cl_p, "w").write(cl_new)
PY

MS=$ROOT/src/startup/mldr/macos/machsrv
INC=(-I"$T/comb/include" -I"$T/comb/provider" -I"$MS")
EXTRA=()
if [ -n "${EXTRA_CFLAGS:-}" ]; then read -r -a EXTRA <<< "$EXTRA_CFLAGS"; fi
CF=(-arch "$ARCH" -O2 -Wall -Wextra -Werror "${INC[@]}" ${EXTRA[@]+"${EXTRA[@]}"})

VOBJS=()
for f in "$T/comb/provider/vdec"/vdec_{ctl,engine,deliver,fmt}.m "$T/comb/provider/vdec"/vdec_{avcc,rings}.c; do
	o="$T/comb/obj/$(basename "$f").o"
	case $f in *.m) A=(-fobjc-arc -Wno-deprecated-declarations) ;; *) A=() ;; esac
	clang "${CF[@]}" ${A[@]+"${A[@]}"} -I"$T/comb/provider/vdec" -c "$f" -o "$o"
	VOBJS+=("$o")
done
W="$T/comb/provider/window"
clang "${CF[@]}" -DDH_ONSCREEN -DDH_KIND_VDEC -I"$W" -fobjc-arc \
	"$T/comb/provider/dh_provider.c" "$T/comb/provider/dh_bootstrap_raw.c" "$T/comb/provider/dh_region.c" \
	"$W/dh_window.c" "$W/dh_window_draw.c" "$W/dh_draw.c" "$W/dh_window_screen.m" "$W/dh_window_menu.m" \
	"${VOBJS[@]}" -framework AppKit -framework QuartzCore -framework IOSurface \
	-framework Foundation -framework CoreMedia -framework CoreVideo -framework VideoToolbox -o "$T/dh-provider"
clang "${CF[@]}" "$T/comb/provider/dh_run.c" "$T/comb/provider/dh_bootstrap_raw.c" \
	"$MS/machsrv.c" "$MS/xpc_lookup.c" "$MS/xpc_dict.c" "$MS/proxy.c" -o "$T/dh-run"

CL_OBJS=()
for f in "$T/comb/client/"*.c; do
	o="$T/comb/obj/cl_$(basename "$f" .c).o"
	clang "${CF[@]}" -DDH_HOST_SIDE -Wno-unused-parameter -I"$T/comb/client" -c "$f" -o "$o"
	CL_OBJS+=("$o")
done
clang "${CF[@]}" -DDH_HOST_SIDE -c "$T/comb/provider/dh_bootstrap_raw.c" -o "$T/comb/obj/cl_bs.o"
libtool -static -o "$T/libdarlinghost_host.a" "${CL_OBJS[@]}" "$T/comb/obj/cl_bs.o"

# Build vt_window_player against Darling's VideoToolbox + qt_mov_probe.c (NO Apple VideoToolbox/AVFoundation).
VT=$ROOT/src/frameworks/VideoToolbox
QT=$ROOT/src/frameworks/QuickTime/src
clang -arch "$ARCH" -O2 -Wall -Wextra -Werror -Wno-unused-parameter -Wno-deprecated-declarations \
	-Wno-macro-redefined -Wno-nullability-completeness \
	-DDARLING_VDEC_DARLINGHOST -DDH_HOST_SIDE ${EXTRA[@]+"${EXTRA[@]}"} \
	-I"$HERE/compat" -I"$VT/include" -I"$VT/src" -I"$QT" \
	-I"$T/comb/include" -I"$T/comb/client" \
	"$HERE/vt_window_player.c" "$VT/src/VTSessions.c" "$VT/src/vt_backend_darlinghost.c" \
	"$VT/src/VTDecompressionProperties.c" "$QT/qt_mov_probe.c" "$T/libdarlinghost_host.a" \
	-framework CoreFoundation -framework CoreMedia -framework CoreVideo -framework CoreGraphics \
	-o "$T/vt_window_player"
for b in dh-provider dh-run vt_window_player; do codesign -s - -f "$T/$b"; done

otool -L "$T/vt_window_player" | grep -E 'VideoToolbox\.framework|AVFoundation\.framework' && fail "linked Apple VT/AVF" || true
nm -gU "$T/vt_window_player" | grep -q '_VTDecompressionSessionCreate$' || fail "missing local VTDecompressionSessionCreate"

for c in a c; do
	run perl -e 'alarm 120; exec @ARGV' "$T/dh-run" --provider "$T/dh-provider" -- \
		"$T/vt_window_player" "$T/clips/$c.mov" "$T/$c.420v.ref" "$T/$c.420f.ref" "$T/$c.BGRA.ref"
done
echo "vt_window OK"

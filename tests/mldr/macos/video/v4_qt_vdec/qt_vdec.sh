#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# End-to-end test: QuickTime qt_mov_probe.c + qt_video.c + qt_video_dh.c decoding real H.264 .mov
# clips over libdarlinghost into a real dh-provider window (DH_EV_PRESENT_DONE).
# Usage: qt_vdec.sh [ARCH]   (env: DH_VDEC_TREE, DH_WIN_TREE, EXTRA_CFLAGS). Prints "qt_vdec OK".
set -euo pipefail

HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../../../../.." && pwd)
DH_VDEC=${DH_VDEC_TREE:-$ROOT/src/desktop-integration/darlinghost}
DH_WIN=${DH_WIN_TREE:-$ROOT/src/desktop-integration/darlinghost}
V2=${V2_DIR:-$HERE/../v2}
if [ ! -f "$V2/clips.sh" ]; then V2="$DH_VDEC/../../../tests/mldr/macos/video/v2"; fi
. "$ROOT/src/startup/mldr/macos/host/host_arch.sh"
ARCH=${1:-${ARCH:-$HOST_ARCH}}
run() { if [ "$ARCH" = "$HOST_ARCH" ]; then "$@"; else arch -"$ARCH" "$@"; fi; }

mkdir -p /tmp/claude
T=$(mktemp -d /tmp/claude/qt-vdec.XXXXXX)
echo "qt_vdec: work dir $T (arch=$ARCH)"
"$V2/clips.sh" "$T/clips"

FW_REF=(-framework AVFoundation -framework CoreMedia -framework CoreVideo -framework VideoToolbox -framework Foundation)
OBJC=(-arch "$ARCH" -fobjc-arc -O2 -Wall -Wextra -Werror -Wno-deprecated-declarations)
clang "${OBJC[@]}" -I"$V2" "$V2/vref_nv12.m" -o "$T/vref" "${FW_REF[@]}"
for c in a c; do
	run "$T/vref" reader BGRA "$T/clips/$c.mov" | cut -d' ' -f2- >"$T/$c.BGRA.ref"
done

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
    s2 = s.replace("#ifdef DH_ONSCREEN\n\t&dh_window_ops,\n#endif",
                   "#ifdef DH_ONSCREEN\n\t&dh_window_ops,\n#endif\n#ifdef DH_KIND_VDEC\n\t&vdec_channel_ops,\n#endif")
    s2 = s2.replace("#ifdef DH_TEST_KIND\nextern const dh_channel_ops dh_test_kind",
                    "#ifdef DH_KIND_VDEC\nextern const dh_channel_ops vdec_channel_ops;\n#endif\n#ifdef DH_TEST_KIND\nextern const dh_channel_ops dh_test_kind")
    assert "vdec_channel_ops" in s2 and "extern const dh_channel_ops vdec_channel_ops;" in s2, "dh_channel.c patch failed"
    s = s2
open(ch_p, "w").write(s)
v = open(vc_p).read()
if "DH_MSG_VDEC_DESTROY,\n\tvdec_schema," in v:
    v2 = v.replace("DH_MSG_VDEC_DESTROY,\n\tvdec_schema,", "DH_MSG_VDEC_DESTROY,\n\t0, 0,\n\tvdec_schema,")
    assert v2 != v, "vdec_ctl.m patch failed"
    open(vc_p, "w").write(v2)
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

QT=$ROOT/src/frameworks/QuickTime/src
clang -arch "$ARCH" -O2 -Wall -Wextra -Werror -DDARLING_VDEC_DARLINGHOST -DDH_HOST_SIDE \
	${EXTRA[@]+"${EXTRA[@]}"} -I"$QT" -I"$T/comb/include" -I"$T/comb/client" \
	"$HERE/qt_vdec_test.c" "$QT/qt_mov_probe.c" "$QT/qt_video.c" "$QT/qt_video_dh.c" \
	"$T/libdarlinghost_host.a" -o "$T/qt_vdec_test"
for b in dh-provider dh-run qt_vdec_test; do codesign -s - -f "$T/$b"; done

run perl -e 'alarm 120; exec @ARGV' "$T/dh-run" --provider "$T/dh-provider" -- \
	"$T/qt_vdec_test" "$T/clips/a.mov" "$T/a.BGRA.ref"
run perl -e 'alarm 120; exec @ARGV' "$T/dh-run" --provider "$T/dh-provider" -- \
	"$T/qt_vdec_test" "$T/clips/c.mov" "$T/c.BGRA.ref" --seek
echo "qt_vdec OK"

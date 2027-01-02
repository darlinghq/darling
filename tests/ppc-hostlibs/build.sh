#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds the host-library tests of the 32-bit guests (tests/mldr/i386_host_libs.c, i386_x11.c, i386_x11_min.c, i386_dbus.c, i386_gl.c, i386_pulse.c,
# i386_pulse_api_reuse.c, i386_wayland.c and i386_xkb_cursor.c) for 32-bit PowerPC,
# linked with the ppc slices of the wrappers of src/native (libFreeType.dylib, libX11.dylib, ...), so that they run
# through the ppc dyld and call the host's libraries through the bridge of mldr (emu/ppc/emu_ppc_hostlib.c).
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output directory> [<installed Darling root>]
#
# The libraries' headers are the host's (/usr/include), after the guest's C library headers, as for i386. The outputs
# are <output directory>/ppc_host_libs, ppc_x11, ppc_x11_min, ppc_dbus, ppc_gl, ppc_pulse, ppc_pulse_api_reuse, ppc_wayland and
# ppc_xkb_cursor. Run them in the guest (DARLING_EMU_GUESTS has
# ppc): `darling shell <output>/ppc_host_libs`, `darling shell <output>/ppc_x11 :99` (an X server on display :99), `darling shell <output>/ppc_x11_min :99` (ditto),
# `darling shell <output>/ppc_dbus <bus address>` (a private dbus-daemon's) and `darling shell <output>/ppc_gl` (Mesa's
# surfaceless EGL platform) and `darling shell <output>/ppc_pulse` (a PulseAudio or PipeWire server) print a line for each check and a PASS line at the end.
# ppc_pulse_api_reuse needs no server.
set -e
B=$(realpath "$1")
T="$2/bin/powerpc-apple-darwin8"
OUT=$(realpath -m "$3")
ROOT=$(realpath "${4:-/usr/local/libexec/darling}")
HERE=$(dirname "$(realpath "$0")")
S=$(realpath "$HERE/../..")
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
mkdir -p "$OUT"
SDK=$S/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk
CFLAGS=(-O1 -mcpu=G3 -mmacosx-version-min=10.5 -std=gnu11 -nostdinc
	-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include"
	-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h"
	-I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include"
	-I"$S/framework-include" -idirafter /usr/include -idirafter /usr/include/freetype2
	# libdbus's architecture header: a 32-bit one where the host has it (its dbus_int64_t is a long long)
	-idirafter /usr/include/dbus-1.0 -idirafter /usr/lib32/dbus-1.0/include -idirafter /usr/lib/i386-linux-gnu/dbus-1.0/include
	-idirafter /usr/lib/dbus-1.0/include -idirafter /usr/lib/x86_64-linux-gnu/dbus-1.0/include -idirafter /usr/lib/aarch64-linux-gnu/dbus-1.0/include)
HELPERS=""
for f in saveFP restFP saveGPR restGPR; do
	"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
	HELPERS="$HELPERS $W/$f.o"
done
LD=$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld
N=$ROOT/usr/lib/native
link() {
	local name=$1 src=$2; shift 2
	"$T-gcc" "${CFLAGS[@]}" -c "$src" -o "$W/$name.o"
	"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/$name" "$B/src/external/csu/ppc/crt1.10.5.o" \
		"$W/$name.o" $HELPERS "$@" -lSystem "$("$T-gcc" -print-libgcc-file-name)"
}
link ppc_host_libs "$S/tests/mldr/i386_host_libs.c" "$N/libFreeType.dylib" "$N/libpng.dylib" "$N/libjpeg.dylib" \
	"$N/libgif.dylib" "$N/libtiff.dylib" "$N/libfontconfig.dylib"
link ppc_x11 "$S/tests/mldr/i386_x11.c" "$N/libX11.dylib" "$N/libXRandR.dylib" "$N/libXi.dylib" "$N/libXcursor.dylib" \
	"$N/libXext.dylib" "$N/libxkbfile.dylib"
link ppc_x11_min "$S/tests/mldr/i386_x11_min.c" "$N/libX11.dylib"
link ppc_dbus "$S/tests/mldr/i386_dbus.c" "$N/libdbus.dylib"
link ppc_gl "$S/tests/mldr/i386_gl.c" "$N/libEGL.dylib" "$N/libGL.dylib"
link ppc_pulse "$S/tests/mldr/i386_pulse.c" "$N/libpulse.dylib"
link ppc_pulse_api_reuse "$S/tests/mldr/i386_pulse_api_reuse.c" "$N/libpulse.dylib"
# the protocol tables of wayland.xml and xdg-shell, as the guest's own (the host's wayland-scanner makes them)
for protocol in /usr/share/wayland/wayland.xml /usr/share/wayland-protocols/stable/xdg-shell/xdg-shell.xml; do
	name=$(basename "$protocol" .xml)
	wayland-scanner private-code "$protocol" "$W/$name-protocol.c"
	"$T-gcc" "${CFLAGS[@]}" -c "$W/$name-protocol.c" -o "$W/$name-protocol.o"
done
link ppc_wayland "$S/tests/mldr/i386_wayland.c" "$W/wayland-protocol.o" "$W/xdg-shell-protocol.o" "$N/libwayland-client.dylib"
link ppc_xkb_cursor "$S/tests/mldr/i386_xkb_cursor.c" "$W/wayland-protocol.o" "$N/libwayland-client.dylib" \
	"$N/libwayland-cursor.dylib" "$N/libxkbcommon.dylib"

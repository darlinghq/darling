#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds the audio tests of the ppc slice for 32-bit PowerPC: ppc_audio_unit.c (the default output unit as a component of the
# Component Manager, and the HAL of Mac OS X 10.4), ppc_audio_queue.c (an AudioQueue), ppc_sound_manager.c (the Sound Manager),
# ppc_sound_mace.c (its MACE expansion), ppc_sound_qdesign.c (its converters with QDesign Music input) and ppc_audiofile.c (AudioFile, ExtAudioFile and AudioConverter), linked with the installed frameworks.
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output directory> [<installed Darling root>]
#
# The outputs are <output directory>/ppc_audio_unit, ppc_audio_queue, ppc_sound_manager and ppc_audiofile. Run them in the
# guest (DARLING_EMU_GUESTS has ppc), with the default sink of a private sound server (ppc_audio_unit takes the argument
# "input" to record from the default source too): each prints a line for each check and PASS at the end.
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
CFLAGS=(-O1 -w -mcpu=G3 -mmacosx-version-min=10.5 -std=gnu11 -nostdinc
	-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include"
	-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h"
	-I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include"
	-I"$S/framework-include" -I"$S/src/CoreAudio/include" -I"$S/src/frameworks/Carbon/CarbonSound/include")
HELPERS=""
for f in saveFP restFP saveGPR restGPR; do
	"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
	HELPERS="$HELPERS $W/$f.o"
done
LD=$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld
link() {
	local name=$1 src=$2; shift 2
	"$T-gcc" "${CFLAGS[@]}" -c "$src" -o "$W/$name.o"
	"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/$name" "$B/src/external/csu/ppc/crt1.10.5.o" \
		"$W/$name.o" $HELPERS "$@" -lSystem "$("$T-gcc" -print-libgcc-file-name)"
}
FRAMEWORKS=(-framework AudioUnit -framework AudioToolbox -framework CoreAudio -framework CoreServices -framework CoreFoundation)
link ppc_audio_unit "$HERE/ppc_audio_unit.c" "${FRAMEWORKS[@]}"
link ppc_audio_queue "$HERE/ppc_audio_queue.c" "${FRAMEWORKS[@]}"
link ppc_sound_manager "$HERE/ppc_sound_manager.c" "${FRAMEWORKS[@]}" -framework Carbon
link ppc_sound_manager_short_sound "$S/tests/src/sound_manager_short_sound.c" "${FRAMEWORKS[@]}" -framework Carbon
link ppc_sound_manager_interrupt_level "$S/tests/src/sound_manager_interrupt_level.c" "${FRAMEWORKS[@]}" -framework Carbon
link ppc_sound_manager_small_buffers "$S/tests/src/sound_manager_small_buffers.c" "${FRAMEWORKS[@]}" -framework Carbon
link ppc_audiofile "$HERE/ppc_audiofile.c" "${FRAMEWORKS[@]}"
link ppc_decode_hash "$S/tests/src/audioconverter_decode_hash.c" "${FRAMEWORKS[@]}"
link ppc_sound_mace "$HERE/ppc_sound_mace.c" "${FRAMEWORKS[@]}" -framework Carbon
link ppc_sound_qdesign "$HERE/ppc_sound_qdesign.c" "${FRAMEWORKS[@]}" -framework Carbon
link ppc_sound_manager_pulse_hung_server "$S/tests/src/sound_manager_pulse_hung_server.c" "${FRAMEWORKS[@]}" -framework Carbon
link ppc_sound_manager_voice_install "$S/tests/src/sound_manager_voice_install.c" "${FRAMEWORKS[@]}" -framework Carbon

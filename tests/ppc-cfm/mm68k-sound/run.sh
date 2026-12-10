#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The Sound Manager trap test: a PEF application (made by make_sound_fixture.c) calls a 68K routine (sound68k.s), which
# plays a square wave through the Sound Manager's traps: SndNewChannel, SndPlayDoubleBuffer with a 68K double-back procedure,
# SndDoImmediate and SndDisposeChannel. The exit status of the program is the number of the check of sound68k.s that failed
# (1 to 99), 0 when all passed.
#
#   run.sh <scratch directory> [<LaunchCFMApp to test>]
#
# Needs m68k-elf-as and objcopy (tools/m68k-toolchain/build.sh; M68K_TC_PREFIX names them, default $HOME/opt/m68k-toolchain) and the
# C compiler of the build machine, and runs in the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS: DPREFIX and PATH
# must name it. The scratch directory is one the guest can write. GUEST_ENV names assignments (NAME=value ...) for the guest's
# environment, for example XDG_RUNTIME_DIR of a private sound server, whose output a caller can record while this runs and check with
# check_capture.py (a 16-bit stereo raw file at 44100 Hz that is not silent and has the square wave's pitch: 22050 Hz / 32).
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
S=$(realpath "$HERE/../../..")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [LaunchCFMApp]}")
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
LAUNCH=${2:-/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp}
[ "$2" ] && LAUNCH=/Volumes/SystemRoot$(realpath "$2")
mkdir -p "$WORK"
"$TC/m68k-elf-as" -m68030 --register-prefix-optional -o "$WORK/sound68k.o" "$HERE/sound68k.s"
"$TC/m68k-elf-objcopy" -O binary -j .text "$WORK/sound68k.o" "$WORK/sound68k.bin"
cc -O1 -w -I"$HERE/.." -I"$S/src/libpef/include" -o "$WORK/make_sound_fixture" "$HERE/make_sound_fixture.c"
"$WORK/make_sound_fixture" "$WORK/sound68k.bin" "$WORK/sound68k.pef"
set +e
timeout 120 darling shell env $GUEST_ENV "$LAUNCH" "/Volumes/SystemRoot$WORK/sound68k.pef"
rc=$?
darling shutdown > /dev/null 2>&1
if [ $rc -eq 0 ]; then echo "PASS: mm68k-sound"; else echo "FAIL: mm68k-sound (check $rc of sound68k.s)"; fi
exit $rc

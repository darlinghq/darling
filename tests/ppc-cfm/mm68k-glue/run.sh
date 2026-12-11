#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The Mixed Mode trap test: a PEF application (made by make_mm68k_fixture.c) calls a 68K routine (traps68k.s), which executes
# Toolbox and Operating System traps that LaunchCFMApp serves with Darling's functions through the generated trap glue
# (tools/classic-gen, Classic/classic_glue.h): Toolbox Utilities, the Resource Manager, menus by handle, rectangles and regions,
# the Trap Manager's availability check (a served trap does not answer _Unimplemented's address, an absent one does) and a
# pointer into low memory (BlockMove from CurApName).
#
#   run.sh <scratch directory> [<LaunchCFMApp to test>]
#
# Needs m68k-elf-as and objcopy (tools/m68k-toolchain/build.sh; M68K_TC_PREFIX names them, default $HOME/opt/m68k-toolchain) and the
# C compiler of the build machine, and runs in the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS: DPREFIX and PATH
# must name it. The scratch directory is one the guest can write (it sees it as /Volumes/SystemRoot<path>). Without a second
# argument the installed LaunchCFMApp runs. Prints PASS (exit 0) or FAIL; the exit status of the program is the number of the check of
# traps68k.s that failed (1 to 99), 0 when all passed.
set -e
HERE=$(dirname "$(realpath "$0")")
S=$(realpath "$HERE/../../..")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [LaunchCFMApp]}")
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
LAUNCH=${2:-/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp}
[ "$2" ] && LAUNCH=/Volumes/SystemRoot$(realpath "$2")
mkdir -p "$WORK"
"$TC/m68k-elf-as" -m68030 --register-prefix-optional -o "$WORK/traps68k.o" "$HERE/traps68k.s"
"$TC/m68k-elf-objcopy" -O binary -j .text "$WORK/traps68k.o" "$WORK/traps68k.bin"
cc -O1 -w -I"$HERE/.." -I"$S/src/libpef/include" -o "$WORK/make_mm68k_fixture" "$HERE/make_mm68k_fixture.c"
"$WORK/make_mm68k_fixture" "$WORK/traps68k.bin" "$WORK/mm68k.pef"
set +e
timeout 120 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/mm68k.pef"
rc=$?
darling shutdown > /dev/null 2>&1
if [ $rc -eq 0 ]; then echo "PASS: mm68k-glue"; else echo "FAIL: mm68k-glue (check $rc of traps68k.s)"; fi
exit $rc

#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# Runs a fixture's run.sh as a test: run-fixture.sh <fixture> <scratch directory>. Skipped (exit 77) without the m68k-elf
# binutils that build the fixture (M68K_TC_PREFIX, default $HOME/opt/m68k-toolchain).
if [ ! -x "${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin/m68k-elf-as" ]; then
	echo "no m68k-elf binutils"
	exit 77
fi
exec "$(dirname "$0")/$1/run.sh" "$2"

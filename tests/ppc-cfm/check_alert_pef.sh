#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the alert fixture (fixture_alert.h) through the installed LaunchCFMApp: a PEF application that has set the screen to 8 bits shows StopAlert(128) from the resources of
# tests/m68k-classic/alert1/alert1.r (its resource file is a sidecar of the application). The alert's window on the screen of a classic program has
# 8-bit pixels, which Quartz cannot draw in: check_alert.py looks at the pixels of the alert's text and of the default button's outline and label,
# presses Return and checks the item. Needs a Darling with DARLING_PPC, the `darling` command on PATH (DPREFIX set), a window system (X11 with a
# window manager and xdotool, or a headless sway, see tests/m68k-classic/sf1/drive.py).
#
#   check_alert_pef.sh <make_fixture, built from make_fixture.c> <output directory> [x11|wayland]
set -eu
HERE=$(dirname "$(realpath "$0")")
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
MODE=${3:-x11}
mkdir -p "$OUT/app"
"$MAKE" alert "$OUT/app/alert.pef"
python3 -B -I "$HERE/../../src/frameworks/Carbon/Classic/resources/rsrc_compile.py" "$OUT/app/alert.pef.rsrc" "$HERE/../m68k-classic/alert1/alert1.r"
exec python3 -B -I "$HERE/../m68k-classic/alert1/check_alert.py" "$MODE" "$OUT/app" alert.pef stdout

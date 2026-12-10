#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the Standard File fixture (fixture_stdfile.h) through the installed LaunchCFMApp and plays the user of its four dialogs (the file panel of
# Navigation Services, which InterfaceLib's StandardPutFile, StandardGetFile, SFGetFile and SFPutFile put up): types a name for the first, chooses
# a file in the second (X11; on Wayland, where no pointer can be injected into a headless sway, it cancels), cancels the third and accepts the
# default name of the fourth. Needs a Darling with DARLING_PPC, the `darling` command on PATH (DPREFIX set), a window system and xdotool (X11) or
# virtual-keyboard-keys (Wayland, $KEYS_INJECTOR, $WAYLAND_DISPLAY, $XDG_RUNTIME_DIR, $SWAYSOCK).
#
#   check_stdfile_pef.sh <make_fixture, built from make_fixture.c> <output directory> [x11|wayland]
set -eu
HERE=$(dirname "$(realpath "$0")")
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
MODE=${3:-x11}
mkdir -p "$OUT/app"
"$MAKE" stdfile "$OUT/app/stdfile.pef"
exec python3 -B -I "$HERE/stdfile_pef_user.py" "$MODE" "$OUT/app"

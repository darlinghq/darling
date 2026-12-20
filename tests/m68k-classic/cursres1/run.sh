#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds and runs the GetCursor Resource Manager fixture. No display is needed.
#   run.sh <scratch directory> [model]
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/CUR1.result"
cd "$WORK"
set +e
systemd-run --user --scope -q -p MemoryMax=4G env DARLING_M68K_MODEL="$MODEL" timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/cursres1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/CUR1.result" "$rc"

#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds and runs the resource-file switching and write fixture.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/RESWRITE1.result" "$WORK/rwrite1f" "$WORK/._rwrite1f"
cd "$WORK"
set +e
systemd-run --user --scope -q -p MemoryMax=4G env DARLING_M68K_MODEL="$MODEL" timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/reswrite1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/RESWRITE1.result" $rc "$WORK/run.log"

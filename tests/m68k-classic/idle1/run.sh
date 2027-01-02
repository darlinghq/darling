#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The idle test: a pure 68k application (idle1) that does nothing but WaitNextEvent with a sleep of half a second (30 ticks) is
# launched by the classic launcher in the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS, on its own classic
# screen. A program that waits for events with a sleep (Inside Macintosh: Macintosh Toolbox Essentials, Event Manager) gives the
# processor up for that time, so the process has to use almost no processor time while it waits: the script reads the processor time
# of the program's process from the host over a window of ten seconds and fails above a few percent of one processor. Needs a window
# system (DISPLAY, or WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland).
#
#   run.sh <scratch directory> [model]          model is DARLING_M68K_MODEL: 68000 (24-bit addressing), 68030 (default), ...
#   IDLE1_SLEEP         the sleep of each WaitNextEvent in ticks (default 30); the program runs for 30 seconds of them
#   IDLE1_POLLS         calls of GetMouse, PtInRect, FrontWindow and SetCursor before each WaitNextEvent (default 0)
#   IDLE1_MAX_PERCENT   the most processor time that passes, in percent of one processor (default 8)
#   M68K_TC_PREFIX      the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL, with the measured percentage.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
MAX=${IDLE1_MAX_PERCENT:-8}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
# 30 seconds of waiting (60 passes at the default sleep of half a second), of which the middle ten are measured
SLEEP=${IDLE1_SLEEP:-30}
PASSES=$((1800 / SLEEP)) SLEEP_TICKS=$SLEEP POLLS=${IDLE1_POLLS:-0} "$HERE/build.sh" "$WORK" > /dev/null
ENVV=(DARLING_M68K_MODEL=$MODEL)
for v in DISPLAY WAYLAND_DISPLAY XDG_RUNTIME_DIR DARLING_APPKIT_BACKEND; do [ -n "${!v:-}" ] && ENVV+=("$v=${!v}"); done
set +e
timeout -s KILL 120 darling shell env "${ENVV[@]}" "$LAUNCH" "/Volumes/SystemRoot$WORK/idle1" > "$WORK/run.log" 2>&1 < /dev/null &
SHELLPID=$!
PID=
for i in $(seq 120); do
	PID=$(ps -eo pid=,args= | awk -v p="$WORK/idle1" 'index($0, p) && !/darling shell/ && !/timeout/ && !/awk/ {print $1; exit}')
	[ -n "$PID" ] && break
	sleep 1
done
if [ -z "$PID" ]; then echo "FAIL: idle1: the program did not start (see $WORK/run.log)"; kill $SHELLPID 2> /dev/null; exit 1; fi
sleep 10
ticks() { awk '{print $14 + $15}' /proc/$PID/stat 2> /dev/null; }
a=$(ticks); sleep 10; b=$(ticks)
wait $SHELLPID 2> /dev/null
if [ -z "$a" ] || [ -z "$b" ]; then echo "FAIL: idle1: the program ended during the measurement (see $WORK/run.log)"; exit 1; fi
CLK=$(getconf CLK_TCK)
PERCENT=$(( (b - a) * 100 / (10 * CLK) ))
if [ "$PERCENT" -le "$MAX" ]; then echo "PASS: idle1 ($MODEL): $PERCENT% of a processor while waiting in WaitNextEvent (at most $MAX%)"; exit 0; fi
echo "FAIL: idle1 ($MODEL): $PERCENT% of a processor while waiting in WaitNextEvent (at most $MAX%)"
exit 1

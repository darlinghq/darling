#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The close button of the classic screen: a pure 68k application (cclose1, bundle signature CCL1) is launched by the classic launcher in
# the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS, the window system is asked to close its window (the close button:
# WM_DELETE_WINDOW on X11, xdg_toplevel close on Wayland), and the test looks at what the program saw:
#   handle      a SIZE with isHighLevelEventAware, a program that quits on the quit Apple event: it gets the event, creates CCLS1.quit and
#               ends, and no question is asked
#   unaware     no SIZE resource, a program that ignores events: the question "force quit?" is asked at once; a second close does not stack
#               another; Escape (Cancel) leaves the program running; a close and Return (Force Quit) ends it
#   ignores     a SIZE with isHighLevelEventAware, a program that ignores the event: the question comes after the wait of 5 seconds; Cancel
#               and then Force Quit as above
# Whether the question is on the screen is read from what the keys do: Return is Force Quit (the default button) and Escape is Cancel, so
# the program ends on Return only if the question is there. Needs a window system (DISPLAY, or WAYLAND_DISPLAY with
# DARLING_APPKIT_BACKEND=wayland, SWAYSOCK and swaymsg, in the environment), xdotool for X11. On Wayland the keys come from KEYS_INJECTOR, the
# virtual-keyboard-keys helper of the CoreGraphics tests (see its header for how to build it; it waits for a client to bind the keyboard, which wtype does not).
#
#   run.sh <scratch directory> <case>
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> <case>}")
CASE=${2:?usage: run.sh <scratch directory> <case>}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
case $CASE in
	handle) FLAGS=0040; HANDLE=1 ;;
	unaware) FLAGS=none; HANDLE=0 ;;
	ignores) FLAGS=0040; HANDLE=0 ;;
	*) echo "run.sh: unknown case $CASE" >&2; exit 2 ;;
esac
WAYLAND=0
[ "${DARLING_APPKIT_BACKEND:-}" = wayland ] && WAYLAND=1
mkdir -p "$WORK"
SIZE_FLAGS=$FLAGS HANDLE=$HANDLE "$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/CCLS1.ready" "$WORK/CCLS1.quit"
cd "$WORK"
fail() { echo "FAIL: cclose1 $CASE: $1"; [ -z "${app:-}" ] || kill "$app" 2> /dev/null || true; exit 1; }
alive() { kill -0 "$app" 2> /dev/null; }
# the window of the screen
find_window() {
	if [ $WAYLAND = 1 ]; then
		swaymsg -t get_tree | grep -q '"name": "cclose1"'
	else
		WID=$(xdotool search --onlyvisible --name '^cclose1$' 2> /dev/null | head -n 1)
		[ -n "$WID" ]
	fi
}
# the close button
close_window() {
	if [ $WAYLAND = 1 ]; then
		swaymsg '[title="cclose1"] kill' > /dev/null
	else
		xdotool windowquit "$WID"
	fi
}
press() { # press KEY (Return or Escape)
	if [ $WAYLAND = 1 ]; then
		swaymsg '[title="cclose1"] focus' > /dev/null
		# evdev codes: Return 28, Escape 1
		case $1 in Return) code=28 ;; Escape) code=1 ;; esac
		"${KEYS_INJECTOR:?KEYS_INJECTOR (virtual-keyboard-keys) is needed on Wayland}" 100 $code:1 $code:0
	else
		xdotool windowfocus "$WID"
		xdotool key "$1"
	fi
}
# wait up to $2 seconds for the application to end
ends_within() {
	for i in $(seq $(($1 * 4))); do alive || return 0; sleep 0.25; done
	return 1
}
darling shell true > /dev/null 2>&1 || sleep 3
# the screen is pinned to 512x342: its SIZE resource makes Automatic give a 68k program 640x480 (classic_screen.h, GUESS S2)
darling shell defaults write org.darlinghq.classic ClassicScreenSize -string 512x342 > /dev/null 2>&1 || { echo "FAIL: cclose1: the screen size cannot be written"; exit 1; }
trap 'darling shell defaults delete org.darlinghq.classic ClassicScreenSize > /dev/null 2>&1' EXIT
set +e
timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/cclose1" > "$WORK/run.log" 2>&1 &
app=$!
for i in $(seq 90); do [ -e "$WORK/CCLS1.ready" ] && break; sleep 1; done
[ -e "$WORK/CCLS1.ready" ] || fail "the application did not start"
for i in $(seq 20); do find_window && break; sleep 0.5; done
find_window || fail "the window of the screen is not there"
sleep 2
case $CASE in
	handle)
		close_window
		ends_within 10 || fail "the application did not quit on the close request"
		[ -e "$WORK/CCLS1.quit" ] || fail "the application ended without the quit Apple event"
		;;
	unaware|ignores)
		if [ $CASE = ignores ]; then
			close_window
			sleep 2
			# (no key now: before the question is there it would reach the program's own event queue, and the question would take it as its answer)
			alive || fail "the application quit although it ignores the quit Apple event"
			sleep 5
		else
			close_window
			sleep 1
			close_window
			sleep 1
		fi
		press Escape
		sleep 1
		alive || fail "Cancel (Escape) did not leave the application running"
		# one question only: the second close did not stack another, so Return now reaches no question
		press Return
		sleep 2
		alive || fail "a second question was stacked behind the first"
		# a new close asks again, and Return is Force Quit
		close_window
		[ $CASE = unaware ] || sleep 6
		sleep 1
		press Return
		ends_within 10 || fail "Force Quit (Return) did not end the application"
		[ ! -e "$WORK/CCLS1.quit" ] || fail "the application handled an event it was not to see"
		;;
esac
wait "$app" 2> /dev/null
echo "PASS: cclose1 $CASE"

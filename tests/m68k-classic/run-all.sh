#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# Runs the guest fixtures (every directory with a run.sh), each case of those that take one, in a window session of its own and unattended.
#
#   run-all.sh <new output directory> [x11|wayland] [fixture[:case]...]
#
# Without names, all of them. x11 (the default) starts an Xvfb with xfconfd and xfwm4 on a private D-Bus session without service activation;
# wayland starts a headless sway. The darling of PATH runs the guest, in $DPREFIX; give it a prefix of its own, nothing else running in it
# (the fixtures write the classic settings of org.darlinghq.classic and shut the container down). M68K_TC_PREFIX as for the fixtures' build.sh; cfm68k also
# needs what common/rez.sh needs. XVFB_DISPLAY (for example :110) picks the X display, else Xvfb picks a free one; SCREEN_SIZE (default
# 1280x1024) is the screen's. Writes one line per run to <output directory>/summary and each run's output to <name>.log; the exit status is
# 0 only if every run passed (77, skipped, counts as passed).
set -u
HERE=$(dirname "$(realpath "$0")")
usage="usage: run-all.sh <new output directory> [x11|wayland] [fixture[:case]...]"
OUT=$(realpath -m "${1:?$usage}")
shift
MODE=x11
case ${1:-} in x11|wayland) MODE=$1; shift ;; esac
[ -n "${DPREFIX:-}" ] || { echo "run-all.sh: set DPREFIX" >&2; exit 2; }
[ ! -e "$OUT" ] || { echo "run-all.sh: $OUT exists; give a new output directory" >&2; exit 2; }

# The cases of the fixtures that take one
declare -A CASES=(
	[applemenu1]="first id128 hostfont"
	[cclose1]="handle unaware ignores"
	[cscreen1]="nosize noflag flag app-on app-off global-on global-off size640 scale1"
	[cscreen2]="screen windows"
	[cscreen3]="screen"
	[cscreen4]="screen menu"
	[cscreen5]="screen24 screen32"
	[ctl1]="screen windows"
	[mbarhide1]="screen windows"
	[mdef1]="screen windows disabled"
	[scrdepth1]="auto-nosize auto-size auto-ppat auto-pict2 auto-pict1 set-1 set-2 set-4 set-8 set-16 set-32 app-beats-global app-auto
		size-auto-colour size-auto-bw size-global size-app size-app-auto size-bw-set"
	[wdef1]="windows screen"
	[winsize1]="default size800 display creator precedence other"
	[wmgr1]="screen windows"
	[wmlow1]="screen windows"
)
specs=("$@")
if [ ${#specs[@]} = 0 ]; then
	for f in "$HERE"/*/run.sh; do
		f=$(basename "$(dirname "$f")")
		if [ -n "${CASES[$f]:-}" ]; then
			for c in ${CASES[$f]}; do specs+=("$f:$c"); done
		else
			specs+=("$f")
		fi
	done
fi

mkdir -p "$OUT/config"
RUNTIME=$(mktemp -d "${TMPDIR:-/tmp}/m68k-run.XXXXXX") || exit 2
pids=()
cleanup() {
	timeout 90 darling shutdown > /dev/null 2>&1
	[ ${#pids[@]} = 0 ] || kill "${pids[@]}" 2> /dev/null
	wait
	rm -r -- "$RUNTIME"
}
trap cleanup EXIT
export XDG_RUNTIME_DIR=$RUNTIME XDG_CONFIG_HOME=$OUT/config
export PULSE_SERVER=unix:$RUNTIME/no-pulse PIPEWIRE_REMOTE=$RUNTIME/no-pipewire
unset DISPLAY WAYLAND_DISPLAY SWAYSOCK XAUTHORITY DARLING_APPKIT_BACKEND
cat > "$OUT/bus.conf" <<XML
<busconfig><type>session</type><listen>unix:path=$RUNTIME/bus</listen><auth>EXTERNAL</auth>
<policy context="default"><allow send_destination="*" eavesdrop="true"/><allow eavesdrop="true"/><allow own="*"/></policy></busconfig>
XML
dbus-daemon --config-file="$OUT/bus.conf" --nofork > "$OUT/dbus.log" 2>&1 &
pids+=($!)
export DBUS_SESSION_BUS_ADDRESS=unix:path=$RUNTIME/bus
sleep 1
# a container that already runs keeps the environment it was started with
timeout 90 darling shutdown > /dev/null 2>&1

if [ $MODE = x11 ]; then
	screen=${SCREEN_SIZE:-1280x1024}x24
	if [ -n "${XVFB_DISPLAY:-}" ]; then
		Xvfb "$XVFB_DISPLAY" -screen 0 $screen -nolisten tcp > "$OUT/xvfb.log" 2>&1 < /dev/null &
		pids+=($!)
		sleep 2
		kill -0 $! 2> /dev/null || { echo "run-all.sh: Xvfb did not start" >&2; exit 2; }
		export DISPLAY=$XVFB_DISPLAY
	else
		Xvfb -displayfd 3 -screen 0 $screen -nolisten tcp 3> "$OUT/display" > "$OUT/xvfb.log" 2>&1 < /dev/null &
		pids+=($!)
		for i in $(seq 100); do [ -s "$OUT/display" ] && break; sleep 0.1; done
		[ -s "$OUT/display" ] || { echo "run-all.sh: Xvfb did not start" >&2; exit 2; }
		export DISPLAY=:$(cat "$OUT/display")
	fi
	# without xfconfd xfwm4 does not minimize windows and offers no window actions
	for x in /usr/lib/xfce4/xfconf/xfconfd /usr/lib/x86_64-linux-gnu/xfce4/xfconf/xfconfd; do
		[ -x $x ] && { $x > "$OUT/xfconfd.log" 2>&1 & pids+=($!); break; }
	done
	sleep 1
	xfwm4 --compositor=off > "$OUT/xfwm4.log" 2>&1 < /dev/null &
	pids+=($!)
	sleep 2
else
	size=${SCREEN_SIZE:-1280x1024}
	# windows float (a tiled window gets the size of the output, not its own); the background is grey, so that black pixels are a program's
	printf '%s\n' "output HEADLESS-1 resolution $size" "output * bg #808080 solid_color" "xwayland disable" \
		"for_window [title=\".*\"] floating enable" > "$OUT/sway.conf"
	WLR_BACKENDS=headless WLR_LIBINPUT_NO_DEVICES=1 WLR_RENDERER=pixman sway -c "$OUT/sway.conf" > "$OUT/sway.log" 2>&1 < /dev/null &
	sway=$!
	pids+=($sway)
	for i in $(seq 100); do
		SWAYSOCK=$(ls "$RUNTIME"/sway-ipc.*.sock 2> /dev/null) && [ -n "$SWAYSOCK" ] && break
		sleep 0.1
	done
	socket=$(ls "$RUNTIME" | grep -E '^wayland-[0-9]+$' | head -1)
	[ -n "$socket" ] || { echo "run-all.sh: sway did not start" >&2; exit 2; }
	export SWAYSOCK WAYLAND_DISPLAY=$socket DARLING_APPKIT_BACKEND=wayland
	# the input helpers of cocotron's tests: a headless sway has no devices of its own
	cocotron=$HERE/../../src/external/cocotron/tests
	helper() { # helper NAME SOURCE XML
		wayland-scanner client-header "$3" "$OUT/config/$4" && wayland-scanner private-code "$3" "$OUT/config/$1-protocol.c" &&
			cc -I"$OUT/config" -o "$OUT/config/$1" "$2" "$OUT/config/$1-protocol.c" $(pkg-config --cflags --libs wayland-client xkbcommon)
	}
	helper wl-input "$cocotron/appkit-global-menu/wl-input.c" "$cocotron/appkit-global-menu/wl-input.xml" wl-input-client.h &&
		helper virtual-keyboard-keys "$cocotron/virtual-keyboard-keys.c" "$cocotron/wayland-virtual-keyboard.xml" virtual-keyboard-client.h ||
		{ echo "run-all.sh: the input helpers cannot be built" >&2; exit 2; }
	export WAYLAND_POINTER=$OUT/config/wl-input KEYS_INJECTOR=$OUT/config/virtual-keyboard-keys
	export PRESS_RETURN="$KEYS_INJECTOR 120 28:1 28:0"
	# one pointer that stays, in the middle of the output (mouselm1 wants it there)
	width=${size%x*} height=${size#*x}
	coproc POINTER { "$WAYLAND_POINTER" "$width" "$height"; }
	pids+=($POINTER_PID)
	read -r -t 10 ready <&"${POINTER[0]}"
fi

failed=0
for spec in "${specs[@]}"; do
	f=${spec%%:*}
	c=
	[ "$f" = "$spec" ] || c=${spec#*:}
	name=${spec//:/-}
	mkdir -p "$OUT/$name"
	if [ $MODE = wayland ]; then
		echo "move $((width / 2)) $((height / 2))" >&"${POINTER[1]}"
		read -r -t 5 ack <&"${POINTER[0]}"
	fi
	args=($c)
	# these take the window system as their third argument, after the processor model
	grep -q 'x11|wayland' "$HERE/$f/run.sh" && args=(68030 $MODE)
	start=$SECONDS
	timeout -s KILL "${RUN_TIMEOUT:-240}" bash "$HERE/$f/run.sh" "$OUT/$name" "${args[@]}" > "$OUT/$name.log" 2>&1 < /dev/null
	rc=$?
	[ $rc = 137 ] && timeout 90 darling shutdown > /dev/null 2>&1
	[ $rc = 0 ] || [ $rc = 77 ] || failed=$((failed + 1))
	# a run that was stopped can leave a setting behind, which would change what the next one sees
	if [ $rc != 0 ] && [ $rc != 77 ]; then
		for key in ClassicScreenSize ClassicScreenDepth ClassicScreenScale ClassicFonts ClassicFontNames; do
			timeout 60 darling shell defaults delete org.darlinghq.classic $key > /dev/null 2>&1 < /dev/null
		done
	fi
	echo "$name rc=$rc $((SECONDS - start))s $(grep -E '^(PASS|FAIL|SKIP)' "$OUT/$name.log" | tail -1)" | tee -a "$OUT/summary"
done
echo "run-all.sh: ${#specs[@]} runs, $failed failed"
[ $failed = 0 ]

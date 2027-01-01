#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Starts dh-run (private bootstrap + host provider, on the screen) and under it ONE guest, waits for the guest's window,
# takes a picture of that window only, and ends what it started, by process id.
#
#   first_window.sh [OPTIONS] GUEST [ARG...]     GUEST: an arm64 executable or an .app, started with dmac run
#   rung 1:  first_window.sh --bin DIR --click GUEST
#   rung 6:  first_window.sh --click --colour 0,128,255 FirstWindow.app
#     --bin DIR       folder with dh-run and dh-provider (default: bin beside this folder)
#     --root DIR      the guest's root, with usr/lib and System/Library/Frameworks (default: root beside this folder)
#     --dmac FILE, --engines DIR   (defaults: dmac in this folder; launcher and dyld of the launch lane)
#     --wait N        seconds to wait for the window (120: the first start from a fresh root takes 14 to 28 s, because macOS
#                     looks at every new library; the next one takes 2 s)
#     --keep N        seconds the window stays afterwards (5); 0: until the guest ends or Ctrl-C
#     --colour R,G,B  the middle of the window must have this colour, each part within 12
#     --activate      the window takes the keyboard, as a started app does; without it the window only comes to the front
#     --click         send one click to the middle and wait for a line that starts with "click" from the guest
#     --close         at the end press the window's close button and wait until the guest ends by itself with status 0
#     --no-vchroot    the guest sees the Mac's own folders and gets only a home and a temporary folder of its own (default: it is
#                     copied into the root and sees only the root, with /Users/guest and /tmp; a compatibility layer, no sandbox)
#     --no-sandbox    without guest.sb, the macOS sandbox profile around the guest alone: reads and writes only the run's folders
#                     and reads the Mac's system libraries, no terminal, no network, no other programs (default: with it)
#     --network       the guest may use the network
#     --memory MB     the guest is ended when it holds more (4096)
#     --no-window     a guest without a window: no dh-run and no provider, the same walls; the guest's output and status are this script's
#     --limit S       with --no-window: the guest is ended after S seconds, status 142 (60; 0: no limit, for an emulated one an hour)
#     --env NAME=VALUE  one more variable for the guest; it gets a short list named here and nothing of the caller's environment
#     --emulated      --no-window for a small x86_64, i386 or ppc program of our own, no app, that lies in the root; --engines needs the
#                     emulators; they have no --vchroot, so its paths are the Mac's, which the sandbox refuses
#     --libsystem FILE, --dylib GUEST_PATH=FILE   with --emulated: handed on to dmac; FILE must lie in the root or in the engines folder
#     --out DIR       logs and picture (a new folder by default)
# Exit: 0 all asked-for things happened, 1 no, 2 usage.
set -u
HERE="$(cd "$(dirname "$0")" && pwd -P)"
BIN="$HERE/../bin" ROOT="$HERE/../root" DMAC="$HERE/dmac" ENG="${ENGINES:-$HERE/../../../../build-macos}" WAIT=120 KEEP=5 COLOUR="" CLICK=0 CLOSE=0 VCH=1 SBX=1 NET=0 MEM=4096 EMU=0 NOWIN=0 LIMIT=60 OUT="" FRONT=(--no-activate) LIBS=() ENVS=()
usage() { echo "first_window: $1" >&2; sed -n '6,34s/^# *//p' "$0" >&2; exit 2; }
while [ $# -gt 0 ]; do
	case "$1" in
	--click) CLICK=1; shift; continue ;;
	--close) CLOSE=1; shift; continue ;;
	--no-vchroot) VCH=0; shift; continue ;;
	--no-sandbox) SBX=0; shift; continue ;;
	--no-window) NOWIN=1; shift; continue ;;
	--emulated) EMU=1 NOWIN=1 VCH=0; shift; continue ;;
	--network) NET=1; shift; continue ;;
	--activate) FRONT=(); shift; continue ;;
	--bin|--dmac|--engines|--root|--wait|--keep|--colour|--memory|--limit|--libsystem|--dylib|--env|--out) [ $# -ge 2 ] || usage "$1 needs a value" ;;
	--*) usage "unknown option $1" ;;
	*) break ;;
	esac
	case "$1" in --bin) BIN=$2 ;; --dmac) DMAC=$2 ;; --engines) ENG=$2 ;; --root) ROOT=$2 ;;
	--wait) WAIT=$2 ;; --keep) KEEP=$2 ;; --colour) COLOUR=$2 ;; --memory) MEM=$2 ;; --limit) LIMIT=$2 ;; --libsystem|--dylib) LIBS+=("$1" "$2") ;; --env) ENVS+=("$2"); case "$2" in [A-Za-z_]*=*) ;; *) usage "--env takes NAME=VALUE" ;; esac ;; --out) OUT=$2 ;; esac
	shift 2
done
[ $# -ge 1 ] || usage "no guest"
case "$WAIT$KEEP$MEM$LIMIT" in *[!0-9]*) usage "--wait, --keep, --memory and --limit take whole numbers" ;; esac
[ "${MEM:-0}" -gt 0 ] || usage "--memory must be above 0"
[ "$NOWIN" = 1 ] || { [ -x "$BIN/dh-run" ] && [ -x "$BIN/dh-provider" ]; } || usage "--bin: no dh-run and dh-provider in '$BIN'"
[ -d "$ROOT" ] || usage "--root: no folder '$ROOT'"
[ -e "$1" ] || usage "no guest '$1'"
[ ! -L "${ROOT%/}" ] || usage "--root: '$ROOT' is a link"
ROOT="$(cd "$ROOT" && pwd -P)"
# the sandbox opens the root and the engines folder to the guest: never the home folder or a folder above it, by any of its names
for h in "$HOME" "$(/usr/bin/perl -e 'print +(getpwuid($<))[7]')"; do
	h="$(cd "$h" 2> /dev/null && pwd -P)" || continue
	for d in "$ROOT" "$(cd "$ENG" 2> /dev/null && pwd -P)"; do
		case "$h/" in "${d%/}"/*) usage "'$d' is the home folder or lies above it" ;; esac
		case "/System/Volumes/Data$h/" in "${d%/}"/*) usage "'$d' is the home folder or lies above it" ;; esac
	done
done
[ -d "$ROOT/usr/lib" ] || usage "--root: '$ROOT' has no usr/lib, so it is no root for a guest"
# An earlier guest could write in this root, and this script works outside the sandbox. So each folder that it makes or writes in there must
# be a real folder and no link, and the work itself is done under a profile that lets it write in the root only, whatever a link says.
real_dirs() { # BASE PATH: every step of PATH below BASE is a folder, or not there yet
	local p="$1" r="$2/" s
	while [ -n "$r" ]; do s="${r%%/*}"; r="${r#*/}"; p="$p/$s"
		[ ! -L "$p" ] || { echo "first_window: STOP: $p is a link, a guest may have planted it; nothing was written, use a fresh root" >&2; exit 2; }
		[ ! -e "$p" ] || [ -d "$p" ] || { echo "first_window: STOP: $p is no folder" >&2; exit 2; }
	done
}
in_root() { /usr/bin/sandbox-exec -p '(version 1)(allow default)(deny file-write*)(allow file-write* (subpath (param "R")) (literal "/dev/null"))' -D "R=$ROOT" "$@"; }
[ -x "$DMAC" ] && { [ "$EMU" = 1 ] || { [ -x "$ENG/dyld/out/test/launch" ] && [ -f "$ENG/dyld/out/dyld" ]; }; } || usage "dmac, or launcher and dyld under '$ENG', are missing"
real() { (cd "$(dirname "$1")" && echo "$(pwd -P)/$(basename "$1")"); }
DMAC="$(real "$DMAC")" ENG="$(cd "$ENG" && pwd -P)"
START=("$DMAC" run --engines "$ENG"); [ "$EMU" = 1 ] || START+=(--root "$ROOT")
GUEST="${1%/}"; shift; case "$(cd "$(dirname "$GUEST")" && pwd -P)/" in "$ROOT"/*) INROOT=1 ;; *) INROOT=0 ;; esac
[ ${#LIBS[@]} = 0 ] || [ "$EMU" = 1 ] || usage "--libsystem and --dylib go with --emulated"
for ((i = 1; i < ${#LIBS[@]}; i += 2)); do
	f="${LIBS[i]}"; [ "${LIBS[i - 1]}" = --libsystem ] || f="${f#*=}"
	case "$(/usr/bin/perl -MCwd -e 'print Cwd::realpath(shift) // ""' "$f")" in "$ROOT"/*|"$ENG"/*) ;; *) usage "${LIBS[i - 1]}: '$f' lies neither in the root nor in the engines folder" ;; esac
done
START+=(${LIBS[@]+"${LIBS[@]}"})
[ "$EMU$SBX" != 10 ] && [ "$EMU$INROOT" != 10 ] || usage "--emulated runs in the sandbox only, and the program must lie in the root"
[ -n "$OUT" ] || OUT="$(mktemp -d "${TMPDIR:-/tmp}/first-window.XXXXXX")"
mkdir -p "$OUT" && OUT="$(cd "$OUT" && pwd -P)" || exit 2
case "$OUT/" in "$ROOT"/*) usage "--out must not lie in the root, the guest could write there" ;; esac
W="$OUT/fw_win"; clang -O1 -Wall -Wextra -Werror -framework ApplicationServices "$HERE/fw_win.c" -o "$W" || exit 2

RUN="" PROV="" WP="" MP=""
alive() { [ -n "$1" ] && kill -0 "$1" 2> /dev/null; }
finish() { # dh-run ends the guest and the provider itself on SIGTERM; it is our child, so its id cannot have been given to another program
	trap - EXIT; [ -z "$WP" ] || kill "$WP" 2> /dev/null
	[ -s "$OUT/memory" ] && { cat "$OUT/memory"; bad=1; }
	[ -z "$MP" ] || kill "$MP" 2> /dev/null
	if [ -n "$RUN" ]; then
		kill -TERM "$RUN" 2> /dev/null
		for _ in $(seq 50); do alive "$RUN" || break; sleep 0.1; done
		alive "$RUN" && { echo "dh-run $RUN did not end in 5 s, killed"; kill -KILL "$RUN"; }
		wait "$RUN" 2> /dev/null; echo "dh-run ended, status $?"; "$W" end "$RUN" 0
		sleep 0.3; alive "$PROV" && { echo "FAIL: the provider $PROV is still there, left alone"; bad=1; }
	fi
	echo "logs: $OUT"; [ "$bad" = 0 ] && echo "ok: first_window" || echo "FAIL: first_window"
	exit "$bad"
}
bad=1
trap finish EXIT; trap 'exit 1' INT TERM HUP
: > "$OUT/guest.out"
T0=$SECONDS
# SCDontUseServer: without it NSApplication waits up to 5 s for a first Apple Event before it shows a window
# The guest gets a home and a temporary folder of its own: without them it takes the real home of the user, and AppKit deletes
# Library/Saved Application State/BUNDLE-ID.savedState there when an app ends, which may belong to a real app with the same id.
if [ "$VCH" = 1 ]; then
	START+=(--vchroot); GHOME=/Users/guest GTMP=/tmp/
	for d in Applications Users/guest/Library tmp; do real_dirs "$ROOT" "$d"; done
	in_root /bin/mkdir -p "$ROOT/Applications" "$ROOT/Users/guest/Library" "$ROOT/tmp" || exit 2
	if [ $INROOT = 0 ]; then IN="$ROOT/Applications/$(basename "$GUEST")"; in_root /bin/rm -rf -x -- "${IN:?}" && in_root /bin/cp -cpR "$GUEST" "$IN" || exit 2; GUEST="$IN"; fi
else real_dirs "$OUT" home/Library; real_dirs "$OUT" tmp; mkdir -p "$OUT/home/Library" "$OUT/tmp"; GHOME="$OUT/home" GTMP="$OUT/tmp/"; fi
if [ "$SBX" = 1 ]; then # dmac and the guest only: dh-run and the provider stay outside
	if [ "$VCH" = 1 ]; then SHOME="$ROOT" STMP="$ROOT"; else SHOME="$OUT/home" STMP="$OUT/tmp"; fi
	[ -f "$HERE/guest.sb" ] || usage "guest.sb is missing beside this script"
	LIB=(); l=""; [ "$EMU" = 0 ] || l="$(otool -L "$ENG/ppc/build/ppcg_host" 2> /dev/null | sed -n 's|^[[:space:]]*\(/[^ ]*/libfmt[.0-9]*dylib\) .*|\1|p' | head -1)"
	if [ -n "$l" ]; then r="$(/usr/bin/perl -MCwd -e 'print Cwd::realpath(shift)' "$l")"; LIB=(-D "ENGLIB=$r" -D "ENGLINK=$l" -D "ENGMID=$(dirname "$r")/$(basename "$l")"); fi
	START=(/usr/bin/sandbox-exec -f "$HERE/guest.sb" -D "ROOT=$ROOT" -D "HOMEDIR=$SHOME" -D "TMP=$STMP" -D "ENG=$ENG" -D "DMAC=$DMAC" -D "NET=$NET" ${LIB[@]+"${LIB[@]}"} "${START[@]}")
fi
# A session of its own, without a terminal: the guest cannot reach the shell outside, and Ctrl-C comes to this script alone, which ends dh-run.
# No open files but input, output and errors. The environment is this list: the caller's may hold tokens and the way to an ssh agent.
own_session() {
	exec /usr/bin/env -i PATH=/usr/bin:/bin USER=guest LOGNAME=guest LANG="${LANG:-C}" HOME="$GHOME" CFFIXED_USER_HOME="$GHOME" TMPDIR="$GTMP" SCDontUseServer=1 ${ENVS[@]+"${ENVS[@]}"} \
		/usr/bin/perl -MPOSIX -e 'POSIX::setsid() > 0 or die "setsid: $!\n"; POSIX::close($_) for 3 .. 255; exec @ARGV or die "exec: $!\n"' "$@"
}
if [ "$NOWIN" = 1 ]; then
	# the guest writes into pipes: with the terminal as its output it could also read from it
	rm -f "$OUT/o" "$OUT/e"; mkfifo "$OUT/o" "$OUT/e" || exit 2; cat < "$OUT/o" & C1=$!; cat < "$OUT/e" >&2 & C2=$!
	quit() { [ -z "$RUN" ] || "$W" end "$RUN" 0; for p in "$MP" "$C1" "$C2"; do [ -z "$p" ] || kill -KILL "$p" 2> /dev/null; done; }
	[ "$EMU" = 0 ] || START+=(--alarm $((LIMIT > 0 && LIMIT < 3590 ? LIMIT + 10 : 3600))) # the engines' own limit, after ours
	trap quit EXIT; trap 'exit 130' INT TERM HUP; cd "$ROOT" || exit 2
	own_session "${START[@]}" "$GUEST" "$@" < /dev/null > "$OUT/o" 2> "$OUT/e" & RUN=$!
	"$W" session "$RUN" 0 "$MEM" "$LIMIT" > "$OUT/memory" & MP=$! # from outside: a guest can switch an alarm off
	{ wait "$RUN"; } 2> /dev/null; rc=$?; "$W" end "$RUN" 0; RUN=""; wait "$MP"; MP=""; wait "$C1" "$C2"; C1="" C2=""; [ ! -s "$OUT/memory" ] || cat "$OUT/memory" >&2
	! grep -q '^FAIL: LIMIT' "$OUT/memory" || rc=142
	exit $rc
fi
own_session "$BIN/dh-run" ${FRONT[@]+"${FRONT[@]}"} --provider "$BIN/dh-provider" -- "${START[@]}" "$GUEST" "$@" > "$OUT/guest.out" 2> "$OUT/run.err" < /dev/null &
RUN=$!
"$W" session "$RUN" "$RUN" "$MEM" 0 > "$OUT/memory" & MP=$! # guest and provider together; dh-run itself then ends by itself
for _ in $(seq 100); do PROV="$(sed -n 's/^dh-run: provider pid=\([0-9]*\) .*/\1/p' "$OUT/run.err" | head -1)"; [ -n "$PROV" ] && break; alive "$RUN" || break; sleep 0.1; done
show() { tail -5 "$OUT/run.err" "$OUT/guest.out"; }
[ -n "$PROV" ] || { echo "FAIL: no provider came up"; show; exit 1; }
echo "provider $PROV is up"
"$W" wait "$PROV" "$WAIT" > "$OUT/win" & WP=$!; wait "$WP"; rc=$?; WP="" # in the background, so that Ctrl-C is heard at once
win="$(cat "$OUT/win")"
if [ $rc != 0 ]; then [ $rc = 3 ] && echo "FAIL: the provider ended before a window came" || echo "FAIL: no window within $WAIT s"; show; exit 1; fi
# The system shows a window growing as it opens, and the first present may come after the window: measure until two looks agree.
for _ in $(seq 10); do sleep 0.4; now="$("$W" wait "$PROV" 0)" || break; [ "$now" = "$win" ] && break; win="$now"; done
read -r id x y w h <<< "$win"; echo "ok: window $id, $w x $h at $x,$y, after $((SECONDS - T0)) s"; bad=0
if screencapture -x -o -l "$id" "$OUT/window.png" 2> "$OUT/screencapture.err" && [ -s "$OUT/window.png" ]; then
	got="$("$W" pixel "$OUT/window.png" 0.5 0.6)"; echo "picture: $OUT/window.png, colour in the middle: $got"
else got=""; echo "no picture: $(head -1 "$OUT/screencapture.err") (Screen Recording right of this terminal?)"; fi
if [ -n "$COLOUR" ]; then
	if awk -v a="$got" -v b="$COLOUR" 'BEGIN{n=split(a,p," "); m=split(b,q,","); if(n!=3||m!=3) exit 1; for(i=1;i<=3;i++){d=p[i]-q[i]; if(d<0)d=-d; if(d>12) exit 1}}'; then echo "ok: colour"; else echo "FAIL: colour '$got', want $COLOUR"; bad=1; fi
fi
if [ "$CLICK" = 1 ]; then
	c=0; n="$(grep -c '^click' "$OUT/guest.out")"
	for try in 1 2; do # the first click on a window that is not active may only activate it, as on macOS
		"$W" click "$PROV" "$id" $((w / 2)) $((h * 6 / 10)) || echo "please click into the window by hand"
		for _ in $(seq $((try * 30))); do [ "$(grep -c '^click' "$OUT/guest.out")" -gt "$n" ] && { c=1; break; }; alive "$RUN" || break; sleep 0.1; done
		[ "$c" = 1 ] && { echo "the click that counted was number $try"; break; }
	done
	[ "$c" = 1 ] && echo "ok: $(grep '^click' "$OUT/guest.out" | tail -1)" || { echo "FAIL: no click reached the guest, two were sent"; bad=1; }
fi
ended() { wait "$RUN"; st=$?; "$W" end "$RUN" 0; RUN=""; } # the guest ended by itself: take its status, leave nothing to end
i=0; while alive "$RUN" && { [ "$KEEP" = 0 ] || [ $i -lt $((KEEP * 10)) ]; }; do sleep 0.1; i=$((i + 1)); done
if ! alive "$RUN"; then
	ended; grep -q '^close' "$OUT/guest.out" && [ "$st" = 0 ] && { echo "ok: the window was closed, the guest ended with 0"; exit "$bad"; }
	echo "FAIL: the guest ended by itself, status $st"; show; exit 1
fi
echo "ok: the window stayed open for $KEEP s"
if [ "$CLOSE" = 1 ]; then
	"$W" close "$PROV" || echo "the press gave an error, which it also does when the program ends over it: the guest's own line decides"
	for _ in $(seq 100); do alive "$RUN" || break; sleep 0.1; done
	alive "$RUN" && { echo "FAIL: the guest still runs 10 s after the close button"; show; exit 1; }
	ended; if grep -q '^close' "$OUT/guest.out" && [ "$st" = 0 ]; then echo "ok: closed, the guest ended with 0"; else echo "FAIL: after the close button the guest ended with $st"; show; bad=1; fi
fi
exit "$bad"

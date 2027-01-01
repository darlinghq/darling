#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# DARLING_MACH_MSG_TESTED=BUILD: in mode raw and on the macOS build it names, the arm64 libSystem starts without the self-test's child, so a
# sandbox may deny fork. In every other case the self-test runs, and under such a sandbox the guest ends loudly with 70.
#   run.sh DMAC ENGINES LIBSYSTEM OUT
set -u
[ $# = 4 ] || { echo "usage: run.sh DMAC ENGINES LIBSYSTEM OUT" >&2; exit 2; }
HERE="$(cd "$(dirname "$0")" && pwd)"; TBD="$HERE/../../../../src/startup/mldr/macos/libsystem/libSystem.tbd"
mkdir -p "$4/root/usr/lib" "$4/home/tmp" && OUT="$(cd "$4" && pwd -P)" && cp "$3" "$OUT/root/usr/lib/libSystem.B.dylib" || exit 2
clang -target arm64-apple-macos11 -O1 -fno-builtin -nostdinc -nostdlib -Wl,-no_fixup_chains "$TBD" "$HERE/guest.c" -o "$OUT/guest" || { echo "TEST NOT BUILT"; exit 2; } # arch-lint: guest
printf '(version 1)\n(allow default)\n(deny process-fork)\n' > "$OUT/nofork.sb"
B="$(sysctl -n kern.osversion)"; bad=0
# Not through first_window.sh, because its profile lets the guest fork: the guest gets its own home and temporary folder here.
try() { # WANT_STATUS WANT_TEXT PROFILE MODE TESTED; - for none
	local p=() m=() rc=0
	[ "$3" = - ] || p=(/usr/bin/sandbox-exec -f "$3")
	[ "$4" = - ] || m=("GUEST_DARLING_MACH_MSG_MODE=$4")
	[ "$5" = - ] || m+=("DARLING_MACH_MSG_TESTED=$5")
	env -i HOME="$OUT/home" CFFIXED_USER_HOME="$OUT/home" TMPDIR="$OUT/home/tmp" PATH=/usr/bin:/bin ${m[@]+"${m[@]}"} perl -e 'alarm 60; exec @ARGV' \
		${p[@]+"${p[@]}"} "$DMAC" run --engines "$ENG" --root "$OUT/root" "$OUT/guest" > "$OUT/out" 2>&1 || rc=$?
	if [ $rc = "$1" ] && grep -q "$2" "$OUT/out"; then echo "ok   $rc ${3##*/} $4 $5"; else echo "FAIL $rc, not $1 with '$2': ${3##*/} $4 $5: $(tail -1 "$OUT/out")"; bad=1; fi
}
DMAC="$1" ENG="$2" N="$OUT/nofork.sb" NO="self-test could not fork"
try 0 "loopback ok" - - -
try 0 "loopback ok" - raw "$B"
try 70 "$NO" "$N" raw -
try 0 "loopback ok" "$N" raw "$B"
try 70 "$NO" "$N" raw 99Z999
try 70 "$NO" "$N" raw "${B}x"
try 70 "$NO" "$N" raw "${B%?}"
try 70 "$NO" "$N" raw ""
try 70 "$NO" "$N" - "$B"
[ $bad = 0 ] && echo "mach_mode PASS" || echo "mach_mode FAIL"
exit $bad

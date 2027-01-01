#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The bridge end to end: a guest of an emulator calls the test provider (trivial.c, in the host executable) through the
# stub of its table, and must see what the same calls made natively see. hostlib_guest.c is that guest, built twice: natively
# against libtrivial (the golden, made here every run) and for each leg's guest arch. A leg is a file hostlib_leg_NAME.sh
# that defines leg_NAME; this script runs every leg it finds (LEGS="ppc" picks), so a new guest arch is a new file.
# A leg gets: D (scratch dir), ROOT, HERE, GOLDEN (the native output), DUMP (hl_dump of the table), and the helpers ok,
# bad (a failed check), bound (a 30 s limit) and need_tool.
# Env: LEGS, KEEP=1 (keep the scratch dir), PPC_PREFIX (the cctools-port toolchain), PPC_LIBS (a directory with
# libdolphin-ppc.a and darwin_ppc.cpp.o, read only: the host is linked from them, nothing is built for Dolphin),
# CORES (default "interpreter cached jit"). No debugger is used.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="${SRC_ROOT:-$(cd "$HERE/../../../.." && pwd)}"
. "$ROOT/src/startup/mldr/macos/host/host_arch.sh"
MH="$ROOT/src/startup/mldr/macos"
D="$(mktemp -d "${TMPDIR:-/tmp}/hostlibrun.XXXXXX")"
[ "${KEEP:-0}" = 1 ] || trap 'rm -rf "$D"' EXIT
FAILS=0
ok() { echo "ok: $*"; }
bad() { echo "FAIL: $*"; FAILS=$((FAILS + 1)); }
bound() { perl -e 'alarm 30; exec @ARGV' -- "$@"; }
need_tool() { [ -x "$1" ] || { echo "FAIL: $1 is missing ($2)"; exit 2; }; }

cc_host() { cc -arch "$HOST_ARCH" -O2 -Wall -Wextra -Werror "$@"; }

echo "== golden: hostlib_guest.c natively against libtrivial"
cc_host -dynamiclib -o "$D/libtrivial.dylib" "$HERE/trivial.c"
cc_host -DHG_ARCH_H='"hostlib_guest_native.h"' -I"$HERE" -o "$D/guest_native" "$HERE/hostlib_guest.c" "$D/libtrivial.dylib"
"$D/guest_native" > "$D/golden.txt"
GOLDEN="$D/golden.txt"
[ "$(wc -l < "$GOLDEN")" -ge 16 ] || { echo "FAIL: the golden has too few lines"; exit 1; }
cc_host -Wno-missing-field-initializers -I"$MH/hostlib" -DHL_LIB=trivial -DHL_LIB_INDEX=HL_LIB_TEST_TRIVIAL -o "$D/hl_dump" "$MH/hostlib/hl_dump.c" "$HERE/gen/trivial.c"
"$D/hl_dump" > "$D/dump.txt"
DUMP="$D/dump.txt"

if [ -z "${LEGS:-}" ]; then
	LEGS=""
	for f in "$HERE"/hostlib_leg_*.sh; do [ -e "$f" ] && LEGS="$LEGS $(basename "$f" .sh | sed 's/^hostlib_leg_//')"; done
fi
for leg in $LEGS; do
	echo "== leg $leg"
	. "$HERE/hostlib_leg_$leg.sh"
	"leg_$leg"
done
[ "$FAILS" = 0 ] || { echo "FAIL: $FAILS check(s) failed"; exit 1; }
echo "PASS hostlib_run"

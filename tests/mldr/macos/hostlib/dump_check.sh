#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# hl_dump built against the libdarlinghost table prints exactly the functions of the library's description, in the
# table's sorted order, none of the host-only names, and an ABI hash that is not the test library's. Env: OUT (scratch dir).
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="${SRC_ROOT:-$(cd "$HERE/../../../.." && pwd)}"
MH="$ROOT/src/startup/mldr/macos/hostlib"
EH="$ROOT/src/startup/mldr/emu/hostlib"
OUT="${OUT:-$(mktemp -d)}"; mkdir -p "$OUT"
fail() { echo "FAIL: dump_check: $*" >&2; exit 4; }

clang -Wall -Werror -DHL_LIB=libdarlinghost -DHL_LIB_INDEX=HL_LIB_LIBDARLINGHOST "$MH/hl_dump.c" "$EH/gen/libdarlinghost.c" -o "$OUT/dh_dump" || fail "hl_dump does not build against the table"
"$OUT/dh_dump" > "$OUT/dh.txt" || fail "hl_dump refused the table (order?)"
clang -Wall -Werror -DHL_LIB=trivial -DHL_LIB_INDEX=HL_LIB_TEST_TRIVIAL "$MH/hl_dump.c" "$HERE/gen/trivial.c" -o "$OUT/th_dump"
"$OUT/th_dump" > "$OUT/th.txt"
awk '$1 == "func" { print $3 }' "$OUT/dh.txt" > "$OUT/got.txt"
awk '$1 == "fn" { print $2 }' "$EH/libdarlinghost.hostlib" | sort > "$OUT/want.txt"
[ -s "$OUT/want.txt" ] || fail "no fn lines in libdarlinghost.hostlib"
! grep -qE '^(dh_host_resolve|dh_bs_look_up|dh_bs_check_in)$' "$OUT/got.txt" || fail "a host-only name is in the table"
diff "$OUT/want.txt" "$OUT/got.txt" > /dev/null || fail "the table's functions differ from the fn lines: $(diff "$OUT/want.txt" "$OUT/got.txt" | head -4 | tr '\n' ' ')"
awk '$1 == "func" { if ($2 != NR - 3) exit 1 }' "$OUT/dh.txt" || fail "the slots are not 0, 1, 2 ... in order"
h=$(sed -n 's/^hash \([0-9a-f]\{16\}\)$/\1/p' "$OUT/dh.txt")
[ -n "$h" ] && [ "$h" != 0000000000000000 ] || fail "no ABI hash: $(head -1 "$OUT/dh.txt")"
[ "$h" != "$(sed -n 's/^hash //p' "$OUT/th.txt")" ] || fail "the ABI hash is the test library's"
[ "$(sed -n 's/^base //p' "$OUT/dh.txt")" = 0x44420000 ] || fail "libdarlinghost does not start at the first trap number: $(sed -n 2p "$OUT/dh.txt")"
[ "$(sed -n 's/^base //p' "$OUT/th.txt")" = 0x4442e000 ] || fail "the test library (index 14) does not start at 0x4442e000: $(sed -n 2p "$OUT/th.txt")"
# the second table: classic's eleven functions from library 1's first number, in the name order of the table
clang -Wall -Werror -DHL_LIB=m68k_bridge -DHL_LIB_INDEX=HL_LIB_M68K_BRIDGE "$MH/hl_dump.c" "$EH/gen/m68k_bridge.c" -o "$OUT/m68k_dump"
"$OUT/m68k_dump" > "$OUT/m68k.txt"
[ "$(sed -n 's/^base //p' "$OUT/m68k.txt")" = 0x44421000 ] || fail "m68k_bridge does not start at 0x44421000: $(sed -n 2p "$OUT/m68k.txt")"
awk '$1 == "fn" { print $2 }' "$EH/m68k_bridge.hostlib" | sort > "$OUT/m68k_want.txt"
awk '$1 == "func" { print $3 }' "$OUT/m68k.txt" > "$OUT/m68k_got.txt"
[ "$(wc -l < "$OUT/m68k_got.txt" | tr -d ' ')" = 11 ] || fail "m68k_bridge has not eleven functions"
diff "$OUT/m68k_want.txt" "$OUT/m68k_got.txt" > /dev/null || fail "the m68k_bridge table's functions differ from its fn lines"
[ "$(sed -n 's/^hash //p' "$OUT/m68k.txt")" != "$h" ] || fail "the ABI hash of m68k_bridge is libdarlinghost's"
echo "ok: hl_dump of the libdarlinghost table: $(wc -l < "$OUT/got.txt" | tr -d ' ') functions, in order, hash $h"

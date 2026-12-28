#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The generator check must read every field of a struct or refuse the struct by name: a dropped field gives
# wrong offsets. Runs on a scratch copy of the trivial library; OUT is the scratch dir.
set -u
HERE=$(cd "$(dirname "$0")" && pwd); OUT=${OUT:-$(mktemp -d)}; mkdir -p "$OUT/gc"
fail() { echo "gen_check_test: FAIL: $*" >&2; exit 1; }
try() { # try NAME OLD NEW: the trivial library with OLD replaced by NEW in trivial.h; prints the check's output
	rm -rf "$OUT/gc/$1"; mkdir -p "$OUT/gc/$1"; cp -R "$HERE/gen" "$HERE"/trivial.[ch] "$HERE/trivial.hostlib" "$OUT/gc/$1/"
	python3 - "$OUT/gc/$1/trivial.h" "$2" "$3" <<'PY'
import sys
p, old, new = sys.argv[1:]
s = open(p).read()
assert s.count(old) == 1, old
open(p, "w").write(s.replace(old, new))
PY
	python3 -I "$HERE/hostlib_gen_check.py" trivial "$OUT/gc/$1" 2>&1
}
O=$(try same "struct th_pl { uint32_t n; uint32_t off[3]; int32_t row[3]; };" "struct th_pl { uint32_t n, off[3]; int32_t row[3]; };") || fail "two fields in one declaration: $O"
O=$(try same2 "struct th_pl { uint32_t n; uint32_t off[3]; int32_t row[3]; };" "struct th_pl { uint32_t n; uint32_t off[3], z; int32_t row[3]; };") && fail "an extra field in a shared declaration matched the table"
echo "$O" | grep -q "differs" || fail "an extra field was not reported as a difference: $O"
for bad in "uint32_t n; float f; uint32_t off[3]; int32_t row[3];" "uint32_t n, off[3]; int32_t *row;" "uint32_t n, off[3]; int32_t row[3]; unsigned : 3;" "uint32_t n, off[3]; int32_t row[N];" "uint32_t n, off[3]; int32_t row[03];" "uint32_t n, off[3]; int32_t row[0];"; do
	O=$(try bad "struct th_pl { uint32_t n; uint32_t off[3]; int32_t row[3]; };" "struct th_pl { $bad };") && fail "accepted: $bad"
	echo "$O" | grep -q "outside this model" || fail "not refused by name: $bad: $O"
done
echo "ok: the generator check reads every field of a struct or refuses it by name"

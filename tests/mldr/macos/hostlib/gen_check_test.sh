#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The generator check must read every field of a struct or refuse the struct by name: a dropped field gives
# wrong offsets. Runs on a scratch copy of the trivial library; OUT is the scratch dir.
set -u
HERE=$(cd "$(dirname "$0")" && pwd); OUT=${OUT:-$(mktemp -d)}; mkdir -p "$OUT/gc"
fail() { echo "gen_check_test: FAIL: $*" >&2; exit 1; }
PL="struct th_pl { uint32_t n; uint32_t off[3]; int32_t row[3]; };"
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
for bad in "uint32_t n; float f; uint32_t off[3]; int32_t row[3];" "uint32_t n, off[3]; int32_t *row;" "uint32_t n, off[3]; int32_t row[3]; unsigned : 3;" "uint32_t n, off[3]; int32_t row[N];" "uint32_t n, off[3]; int32_t row[2][2];" "uint32_t n, off[3]; int32_t row[0];"; do
	O=$(try bad "struct th_pl { uint32_t n; uint32_t off[3]; int32_t row[3]; };" "struct th_pl { $bad };") && fail "accepted: $bad"
	echo "$O" | grep -q "outside this model" || fail "not refused by name: $bad: $O"
done
# The compiler reads the array length: 03 is 3, and 010 is 8 (a different struct, so the table differs).
O=$(try oct "$PL" "struct th_pl { uint32_t n; uint32_t off[3]; int32_t row[03]; };") || fail "[03] is the length 3: $O"
O=$(try oct8 "$PL" "struct th_pl { uint32_t n; uint32_t off[3]; int32_t row[010]; };") && fail "[010] matched the table of [3]"
echo "$O" | grep -q "differs" || fail "[010] was not read as 8: $O"

# A header written the way darlinghost.h is: typedef names that differ from the tag, void pointers, macros as array
# lengths, comments in the middle of a declaration, a prototype over several lines, static inline functions and
# _Static_assert. The table is written from it and must have the measured sizes and the right type names.
S="$OUT/gc/synth"; rm -rf "$S"; mkdir -p "$S/gen"
cat > "$S/synth.h" <<'H'
#ifndef SYNTH_H
#define SYNTH_H
#include <stdint.h>
#include <stddef.h>
#define SY_N 3u
#define SY_NEXT(n) ((n) + 1)
// a line comment
typedef struct sy_info_s {
	int32_t x, y; /* origin */
	uint32_t w, h /* points */, scale;
	uint32_t lane[SY_N], pad[SY_NEXT(1)];
} sy_info_t;
typedef struct sy_rect { int32_t x, y, w, h; } sy_rect;
struct sy_plain { uint8_t b[SY_N]; int16_t s; };
struct sy_oct { uint8_t o[010]; };
static inline uint64_t sy_u64(uint32_t lo, uint32_t hi) { return ((uint64_t)hi << 32) | lo; }
_Static_assert(sizeof(sy_rect) == 16, "rect");
int32_t sy_get(uint32_t conn, sy_info_t *out,
               const void *data, uint32_t bytes, /* the length of data */
               void *dst, uint32_t dst_bytes, const struct sy_info_s *back, const struct sy_plain *p, const sy_rect *r);
int32_t sy_set(uint32_t conn, const sy_rect *rs, uint32_t n_rs, const struct sy_oct *o);
#endif
H
cat > "$S/synth.c" <<'C'
#pragma clang diagnostic ignored "-Wunused-parameter"
#include <synth.h>
int32_t sy_get(uint32_t conn, sy_info_t *out, const void *data, uint32_t bytes, void *dst, uint32_t dst_bytes,
               const struct sy_info_s *back, const struct sy_plain *p, const sy_rect *r) { return 0; }
int32_t sy_set(uint32_t conn, const sy_rect *rs, uint32_t n_rs, const struct sy_oct *o) { return 0; }
C
printf 'library synth\nsoname libsynth.dylib\ninclude <synth.h>\nfn sy_get 2:out 3:count=4 5:out 5:count=6\nfn sy_set 2:count=3 4:in\n' > "$S/synth.hostlib"
python3 -I "$HERE/hostlib_gen_check.py" synth "$S" --write > /dev/null; [ $? = 3 ] || fail "no table written for the synthetic library"
O=$(python3 -I "$HERE/hostlib_gen_check.py" synth "$S" 2>&1) || fail "the written table does not check: $O"
G="$S/gen/synth.c"
has() { grep -q -- "$1" "$G" || fail "synthetic table: no $2 ($1)"; }
has 'EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 0, 7, { 40, 40, 40 }, { 4, 4, 4 }, [0-9]* /\* sy_info_t \*/' "typedef name, size 40 and 7 fields for sy_info_s"
has '/\* struct sy_plain \*/' "plain struct under its tag"
has 'EMU_HL_STRUCT.*{ 6, 6, 6 }, { 2, 2, 2 }.*sy_plain' "sy_plain measured at 6 bytes, aligned 2"
has 'EMU_HL_ARRAY.*, 3, { 12, 12, 12 }.*unsigned int\[3\]' "a macro length 3"
has 'EMU_HL_ARRAY.*, 2, { 8, 8, 8 }.*unsigned int\[2\]' "a function-like macro length 2"
has 'EMU_HL_ARRAY.*, 8, { 8, 8, 8 }.*unsigned char\[8\]' "an octal length 010 is 8"
has '/\* const void \* \*/' "const void pointer"
has 'EMU_HL_VOID, 0, 0, 0, 0, { 0, 0, 0 }, { 0, 0, 0 }, [0-9]* /\* void \*/' "the void type"
has '/\* const sy_info_t \*/' "the const struct spelled by its tag, found under the typedef name"
! grep -q 'sy_info_s' "$G" || fail "the tag sy_info_s became a type of its own"
! grep -q 'sy_u64\|_Static' "$G" || fail "a static inline function or an assert reached the table"
has 'int (unsigned int, sy_info_t \*, const void \*, unsigned int, void \*, unsigned int, const sy_info_t \*, const struct sy_plain \*, const sy_rect \*)' "the multi-line prototype"

# Each form the model does not have is refused by name, not read wrongly.
try2() { # try2 OLD NEW: the synthetic header with OLD replaced by NEW; prints the check's output
	rm -rf "$OUT/gc/s2"; mkdir -p "$OUT/gc/s2"; cp -R "$S/gen" "$S"/synth.[ch] "$S/synth.hostlib" "$OUT/gc/s2/"
	python3 - "$OUT/gc/s2/synth.h" "$1" "$2" <<'PY'
import sys
p, old, new = sys.argv[1:]
s = open(p).read()
assert s.count(old) == 1, old
open(p, "w").write(s.replace(old, new))
PY
	python3 -I "$HERE/hostlib_gen_check.py" synth "$OUT/gc/s2" 2>&1
}
for bad in "#endif|typedef int myint;
#endif" "#endif|int sy_global;
#endif" "#endif|uint32_t sy_wide(uint32_t a);
#endif" "#endif|int32_t sy_val(sy_rect r);
#endif" "#endif|int32_t sy_pp(uint32_t **p);
#endif" "#endif|int32_t sy_none(void);
#endif" "#endif|int32_t sy_flt(float f);
#endif" "#endif|int32_t dh_host_resolve(uint32_t x);
#endif" "uint32_t lane[SY_N]|uint32_t lane[SY_UNKNOWN]" "uint32_t lane[SY_N]|uint32_t lane[SY_N - 3]" "#endif|struct sy_plain { uint8_t z; };
#endif" "#include <stddef.h>|#include <stddef.h>
#include <string.h>"; do
	O=$(try2 "${bad%%|*}" "${bad#*|}") && fail "accepted: ${bad#*|}"
	echo "$O" | grep -q "outside this model\|preprocessor failed\|host-only" || fail "not refused by name: ${bad#*|}: $O"
done

# What differs between the ABIs is refused by name, in the normal check: a conditional field (the header is read by each
# compiler), a size or an array length that depends on the pointer size.
for c in "#ifdef __LP64__|uint32_t big;|reads differently" "#ifdef __BIG_ENDIAN__|uint32_t big;|reads differently" "#if __ENVIRONMENT_MAC_OS_X_VERSION_MIN_REQUIRED__ > 1060|uint32_t big;|reads differently"; do
	IFS='|' read -r cond field want <<< "$c"
	O=$(try2 "uint32_t lane[SY_N], pad[SY_NEXT(1)];" "$cond
	$field
#endif
	uint32_t lane[SY_N], pad[SY_NEXT(1)];") && fail "a field under $cond was accepted"
	echo "$O" | grep -q "$want" || fail "a field under $cond was not named: $O"
done
O=$(try2 "uint8_t b[SY_N]; int16_t s;" "uint8_t b[sizeof(void *)]; int16_t s;") && fail "a size that depends on the pointer size was accepted"
echo "$O" | grep -q "struct sy_plain differs between the ABIs" || fail "a size that depends on the pointer size was not named: $O"
O=$(try2 "uint8_t o[010];" "uint32_t x; uint8_t o[sizeof(void *) == 4 ? 1 : 3];") && fail "a length that depends on the pointer size was accepted"
echo "$O" | grep -q "array o has length" || fail "a length that depends on the pointer size was not named: $O"
# --model: no table, no provider source, and it says so; without it a missing synth.c is an error, never a skip.
O=$(python3 -I "$HERE/hostlib_gen_check.py" synth "$S" --model 2>&1) || fail "--model on the synthetic library: $O"
echo "$O" | grep -q "^skipped: exports_check" || fail "--model did not say that it skips exports_check: $O"
rm -rf "$OUT/gc/s3"; mkdir -p "$OUT/gc/s3"; cp -R "$S/gen" "$S"/synth.h "$S/synth.hostlib" "$OUT/gc/s3/"
O=$(python3 -I "$HERE/hostlib_gen_check.py" synth "$OUT/gc/s3" 2>&1) && fail "a missing synth.c was skipped without --model"
echo "$O" | grep -q "no synth.c" || fail "a missing synth.c was not named: $O"

# Annotations name arguments of the right kind; a function without an fn line, a host-only name and a repeated fn are refused.
try3() { # try3 OLD NEW: synth.hostlib with OLD replaced by NEW, checked with --model
	rm -rf "$OUT/gc/s4"; mkdir -p "$OUT/gc/s4"; cp -R "$S/gen" "$S"/synth.[ch] "$S/synth.hostlib" "$OUT/gc/s4/"
	python3 - "$OUT/gc/s4/synth.hostlib" "$1" "$2" <<'PY'
import sys
p, old, new = sys.argv[1:]
s = open(p).read()
assert s.count(old) == 1, old
open(p, "w").write(s.replace(old, new))
PY
	python3 -I "$HERE/hostlib_gen_check.py" synth "$OUT/gc/s4" --model 2>&1
}
for c in "4:in|1:out|is on argument 1" "2:count=3|2:count=4|is not another uint32 value" "2:count=3|2:count=9|is not another uint32 value" \
	"2:count=3|2:count=0|is not another uint32 value" "5:out|5:string|is on argument 5" "2:count=3 4:in|2:count=3 4:in 9:out|names argument 9" \
	"fn sy_set 2:count=3 4:in||no fn line" \
	"4:in|4:out|is const" "2:out|2:in|is not const" "2:out|2:out 2:in|is not const" "2:out |  |is not const" "3:count=4 ||no count" \
	"2:count=3 4:in|4:in|no count" "5:count=6|5:count=1|not the one after the pointer" "3:count=4|3:count=6|not the one after the pointer" \
	"library synth|library other|must follow from the file name" "soname libsynth.dylib|soname synth.dylib|must follow from the file name"; do
	IFS='|' read -r old new want <<< "$c"
	O=$(try3 "$old" "$new") && fail "a rule was not applied: $old -> $new"
	echo "$O" | grep -q "$want" || fail "the rule '$want' was not named for $old -> $new: $O"
done
try3h() { # try3h OLD NEW: synth.h with OLD replaced by NEW, checked with --model
	rm -rf "$OUT/gc/s5"; mkdir -p "$OUT/gc/s5"; cp -R "$S/gen" "$S"/synth.[ch] "$S/synth.hostlib" "$OUT/gc/s5/"
	python3 - "$OUT/gc/s5/synth.h" "$1" "$2" <<'PY'
import sys
p, old, new = sys.argv[1:]
s = open(p).read()
assert s.count(old) == 1, old
open(p, "w").write(s.replace(old, new))
PY
	python3 -I "$HERE/hostlib_gen_check.py" synth "$OUT/gc/s5" --model 2>&1
}
for c in "uint32_t n_rs, const struct sy_oct|uint32_t rows, const struct sy_oct|does not call a count" \
	"const sy_rect *rs, uint32_t n_rs|const sy_rect *r1, uint32_t n_rs|takes no count"; do
	IFS='|' read -r old new want <<< "$c"
	O=$(try3h "$old" "$new") && fail "a header rule was not applied: $old -> $new"
	echo "$O" | grep -q "$want" || fail "the rule '$want' was not named: $O"
done
O=$(try3 "fn sy_set 2:count=3 4:in" "fn sy_set 2:count=3 4:in
fn sy_set") && fail "a repeated fn line was accepted"
echo "$O" | grep -q "twice" || fail "a repeated fn line was not named: $O"
O=$(try3 "fn sy_set 2:count=3 4:in" "fn sy_set 2:count=3 4:in
fn dh_host_resolve") && fail "a host-only name was accepted in the table"
echo "$O" | grep -q "host-only" || fail "a host-only name was not named: $O"
# A change of comments in the header changes nothing: the check reads tokens, not text.
O=$(try3h "// a line comment" "// a line comment, changed
/* and a new block comment, with a dh_fake(uint32_t x) prototype in it */") || fail "a comment-only change broke the check: $O"
# A table that is missing, or no longer the header's, is refused (in --model too).
rm -rf "$OUT/gc/s6"; mkdir -p "$OUT/gc/s6"; cp -R "$S"/synth.[ch] "$S/synth.hostlib" "$OUT/gc/s6/"
O=$(python3 -I "$HERE/hostlib_gen_check.py" synth "$OUT/gc/s6" --model 2>&1) && fail "a missing table was accepted in --model"
echo "$O" | grep -q "no gen/synth.c" || fail "a missing table was not named: $O"
# A library has 4096 trap numbers (hl_slots.h): a header with one function more is refused at build time, by count.
B="$OUT/gc/big"; rm -rf "$B"; mkdir -p "$B/gen"
python3 - "$B" <<'PY'
import sys
d = sys.argv[1]
n = 4097
open(d + "/big.h", "w").write("#include <stdint.h>\n" + "".join("int32_t bg_%04d(uint32_t a, uint32_t *o);\n" % i for i in range(n)))
open(d + "/big.hostlib", "w").write("library big\nsoname libbig.dylib\ninclude <big.h>\n\n" + "".join("fn bg_%04d 2:out\n" % i for i in range(n)))
PY
O=$(python3 -I "$HERE/hostlib_gen_check.py" big "$B" --model 2>&1) && fail "4097 functions were accepted"
echo "$O" | grep -q "declares 4097 functions, and a library has 4096 trap numbers" || fail "the function count was not named: $O"
echo "ok: the generator check reads every field of a struct or refuses it by name"

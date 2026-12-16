#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Thread-local variables (exe, linked dylib, dlopen'ed dylib) through the ported dyld and our libSystem, diffed against the host, a register
# check of the thunk, and mutation probes. Needs run.sh's $OUT/test/{launch,dyld}. Env: OUT, MUSL. Prints "tlv PASS".
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/dyld/out}"
T="$OUT/test"
D="$OUT/tlv" # only ever written, never deleted: every output below is overwritten in place
LS="$REPO/src/startup/mldr/macos/libsystem"
export MUSL="${MUSL:-$REPO/build-macos/musl}"
[ -x "$T/launch" ] && [ -x "$T/dyld" ] || { echo "FAIL: $T/launch and $T/dyld are missing; run run.sh"; exit 2; }
limit() { perl -e 'alarm 30; exec @ARGV' -- "$@"; }
mkdir -p "$D/ls" "$D/root/usr/lib" "$D/root/app/lib" "$D/ref/lib" "$D/work"
R="$(cd "$D/root" && pwd -P)"; REF="$(cd "$D/ref" && pwd -P)"
sign() { codesign -s - -f "$@" 2> /dev/null; }

# --- build: the private libSystem, two dylibs with thread-local variables, the guest; the same sources for the host
"$LS/build.sh" "$LS" "$D/ls"
cp "$D/ls/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib"
RES="$(clang -print-resource-dir)/include"
OLCF=(-arch arm64 -O1 -fno-stack-protector -ffreestanding -fno-builtin -nostdlib)
for l in TL:tlv_lib TD:tlv_dyn; do
	clang "${OLCF[@]}" -dynamiclib -Wl,-no_fixup_chains -Wl,-not_for_dyld_shared_cache -install_name "/app/lib/lib${l%%:*}.dylib" -L"$LS" -lSystem "$HERE/${l##*:}.c" -o "$R/app/lib/lib${l%%:*}.dylib"
	clang -arch arm64 -O1 -dynamiclib -install_name "$REF/lib/lib${l%%:*}.dylib" "$HERE/${l##*:}.c" -o "$REF/lib/lib${l%%:*}.dylib"
done
clang -arch arm64 -O1 -Wall -nostdinc -isystem "$LS/libc/include" -isystem "$RES" -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -L"$LS" -lSystem \
	"$HERE/tlv_main.c" "$HERE/tlv_regs.s" "$R/app/lib/libTL.dylib" -o "$R/app/tlv_main"
clang -arch arm64 -O1 -Wall "$HERE/tlv_main.c" "$HERE/tlv_regs.s" "$REF/lib/libTL.dylib" -o "$REF/tlv_main"
sign "$R/app/lib/libTL.dylib" "$R/app/lib/libTD.dylib" "$R/app/tlv_main" "$REF/lib/libTL.dylib" "$REF/lib/libTD.dylib" "$REF/tlv_main"
# edge guests (ours only): a template one byte past a heap class, a 32-aligned variable, and 32 / 33 dlopen'ed dylibs that carry variables
for g in tlv_edge tlv_align; do
	clang -arch arm64 -O1 -Wall -nostdinc -isystem "$LS/libc/include" -isystem "$RES" -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -L"$LS" -lSystem "$HERE/$g.c" -o "$R/app/$g"
	sign "$R/app/$g"
done
for i in $(seq 0 32); do
	clang "${OLCF[@]}" -dynamiclib -Wl,-no_fixup_chains -Wl,-not_for_dyld_shared_cache -install_name "/app/lib/libM$i.dylib" -DFN=m_get_$i -DVAL=$((i + 1)) -L"$LS" -lSystem "$HERE/tlv_many_lib.c" -o "$R/app/lib/libM$i.dylib"
	sign "$R/app/lib/libM$i.dylib"
done
clang -arch arm64 -O1 -nostdinc -isystem "$LS/libc/include" -isystem "$RES" -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -L"$LS" -lSystem "$HERE/tlv_many.c" -o "$R/app/tlv_many"
sign "$R/app/tlv_many"
otool -l "$R/app/tlv_main" | grep -q "S_THREAD_LOCAL_VARIABLES\|sectname __thread_vars" || { echo "FAIL: the guest has no thread-local variables"; exit 1; }
echo "ok: built the private root (libSystem, libTL, libTD, tlv_main with __thread_vars) and the host reference from the same sources"

rc=0
run_ours() { local root="$1"; shift; rc=0; (cd "$D/work" && limit env -i "$T/launch" --root "$root" "$T/dyld" "$root/app/tlv_main" "$@" < /dev/null > "$D/ours.out" 2> "$D/ours.err") || rc=$?; }
run_ours_prog() { local root="$1" prog="$2"; shift 2; rc=0; (cd "$D/work" && limit env -i "$T/launch" --root "$root" "$T/dyld" "$root/app/$prog" "$@" < /dev/null > "$D/ours.out" 2> "$D/ours.err") || rc=$?; }
run_ref() { rc=0; (cd "$D/work" && limit env -i "$REF/tlv_main" "$@" < /dev/null > "$D/ref.out" 2> "$D/ref.err") || rc=$?; }
die() { echo "FAIL: $*"; echo "--- rc=$rc"; cat "$D/ours.out" "$D/ours.err"; exit 1; }

check_all() { # root: nonzero on the first failed check
	local root="$1"
	run_ours "$root" /app/lib; [ "$rc" = 0 ] || { echo "tlv_main rc=$rc: $(head -c 300 "$D/ours.err") $(tail -2 "$D/ours.out")"; return 1; }
	run_ref "$REF/lib"; [ "$rc" = 0 ] || { echo "host reference rc=$rc"; return 1; }
	cmp -s "$D/ours.out" "$D/ref.out" || { echo "differs from the host:"; diff "$D/ref.out" "$D/ours.out" | head -10; return 1; }
	! grep -q "NO" "$D/ours.out" && [ "$(grep -c . "$D/ours.out")" -ge 10 ] || { echo "reports a failure:"; cat "$D/ours.out"; return 1; }
	run_ours "$root" /app/lib regs; [ "$rc" = 0 ] && [ "$(cat "$D/ours.out")" = "registers changed by the thunk: 0" ] || { echo "thunk registers: $(cat "$D/ours.out") rc=$rc"; return 1; }
	local m ro want
	want="$(printf 'dtors registered\ntlv dtor 2\ntlv dtor 1\natexit 2\natexit 1')"
	for m in dtor dtor-exit; do
		run_ours "$root" /app/lib "$m"; ro=$rc; run_ref "$REF/lib" "$m"
		[ "$ro" = "$rc" ] && [ "$(cat "$D/ours.out")" = "$want" ] && cmp -s "$D/ours.out" "$D/ref.out" || { echo "$m: rc ours=$ro host=$rc, ours: $(tr '\n' '|' < "$D/ours.out")"; return 1; }
	done
	run_ours "$root" /app/lib; run_edge "$root" || return 1
	return 0
}
run_edge() { # ours-only guests; each run leaves its output in $D/ours.*
	local root="$1"
	run_ours_prog "$root" tlv_edge; [ "$rc" = 0 ] && [ "$(cat "$D/ours.out")" = "storage holds the template: yes" ] || { echo "tlv_edge: rc=$rc $(cat "$D/ours.out")"; return 1; }
	run_ours_prog "$root" tlv_align; [ "$rc" = 73 ] && grep -q "aligned beyond 16" "$D/ours.err" || { echo "tlv_align: rc=$rc $(head -c 200 "$D/ours.err")"; return 1; }
	run_ours_prog "$root" tlv_many 32; [ "$rc" = 0 ] && [ "$(cat "$D/ours.out")" = "sum 528" ] || { echo "many32: rc=$rc $(cat "$D/ours.out") $(head -c 200 "$D/ours.err")"; return 1; }
	run_ours_prog "$root" tlv_many 33; [ "$rc" = 73 ] && grep -q "too many images" "$D/ours.err" || { echo "many33: rc=$rc $(head -c 200 "$D/ours.err")"; return 1; }
	return 0
}
echo "== differential: ours against the host"
check_all "$R" || die "the differential run"
echo "ok: __thread variables (initialised, zero filled, array, a rebased pointer in the template) in the program, in a linked dylib and in a dlopen'ed dylib: identical stdout to the host"
echo "ok: _tlv_atexit destructors run newest first before the atexit handlers, on main's return (status 4) and on exit(3): same stdout and status as the host"
echo "ok: fail-loud limits: the block holds a template one byte past a heap class, a 32-aligned variable stops the process (73), 32 images with variables work (sum 528) and the 33rd stops it (73)"
echo "ok: the thunk preserves x1-x17 (x16, x17 are scratch in the platform ABI; ours keeps them anyway) and all 128 bits of v0-v31 (sentinel check, ours only)"

echo "== mutation probes (each breaks one piece of the TLV runtime and the suite must notice)"
mutate() { # name file sed-expression
	local name="$1" file="$2" expr="$3" M="$D/mut/$1"
	mkdir -p "$M/src" "$M/out" "$M/root/usr/lib" "$M/root/app"
	cp "$LS"/*.s "$LS"/*.c "$LS"/*.h "$LS"/*.tbd "$LS"/strip_dep.py "$LS"/tbd_symbols.py "$LS"/build.sh "$M/src/"
	cp -R "$LS/libc" "$M/src/libc"
	cp "$M/src/$file" "$M/src/$file.orig"
	sed -i '' -e "$expr" "$M/src/$file"
	cmp -s "$M/src/$file" "$M/src/$file.orig" && { echo "FAIL: mutation $name changed nothing"; exit 1; }
	"$M/src/build.sh" "$M/src" "$M/out"
	cp "$M/out/libSystem.B.dylib" "$M/root/usr/lib/"
	cp -R "$R/app/." "$M/root/app/"
	if check_all "$(cd "$M/root" && pwd -P)" > "$D/mut/$name.log" 2>&1; then echo "FAIL: mutation '$name' survived the suite"; exit 1; fi
	echo "ok: mutation '$name' is caught ($(head -1 "$D/mut/$name.log" | cut -c1-110))"
}
mkdir -p "$D/mut"
mutate offset_ignored libsystem_tlv.c 's/return im->block + d->offset;/return im->block;/'
mutate template_not_copied libsystem_tlv.c '/^\t\tmemcpy(im->block, im->tmpl, im->init);/d'
mutate bss_not_zeroed libsystem_tlv.c '/^\t\tmemset(im->block + im->init, 0/d'
mutate init_tail_lost libsystem_tlv.c 's/im->init = e.init_end > e.lo ? e.init_end - e.lo : 0;/im->init = e.init_end > e.lo ? e.init_end - e.lo - 8 : 0;/'
mutate key_shared libsystem_tlv.c 's/d\[n\].key = key;/d[n].key = 0;/'
mutate hook_not_registered libsystem_tlv.c 's/^__attribute__((visibility("hidden"))) void libsystem_tlv_init(void) { .*/__attribute__((visibility("hidden"))) void libsystem_tlv_init(void) {}/'
mutate third_image_skipped libsystem_tlv.c 's/^\tif (nimages == MAX_IMAGES)/\tif (nimages >= 2) return;\n&/'
mutate dtors_fifo libsystem_tlv.c 's/d->fn = fn; d->arg = arg; d->next = dtors;/d->fn = fn; d->arg = arg; d->next = 0; { struct dtor **q = \&dtors; while (*q) q = \&(*q)->next; *q = d; return; }/'
mutate dtors_not_run libsystem_dyld.c '/^\tlibsystem_tlv_run_dtors();$/d'
mutate dtors_after_atexit libsystem_dyld.c 's/^\tlibsystem_tlv_run_dtors();$/\t(void)0;/;s/^\t__stdio_exit();$/\tlibsystem_tlv_run_dtors();\n&/'
mutate thunk_not_installed libsystem_tlv.c 's/d\[n\].thunk = (void (\*)(void \*))tlv_get_addr;/d[n].thunk = d[n].thunk;/'
mutate thunk_q0_clobbered libsystem_tlv.s '/ldp q0, q1, \[sp, #160\]/d'
mutate thunk_q31_clobbered libsystem_tlv.s 's/ldp q30, q31, \[sp, #512\]/ldr q30, [sp, #512]\
\tmovi v31.16b, #0/'
mutate thunk_x8_clobbered libsystem_tlv.s 's/ldp x7, x8, \[sp, #64\]/ldr x7, [sp, #64]\
\tmov x8, #0/'
mutate thunk_x17_clobbered libsystem_tlv.s 's/ldr x17, \[sp, #144\]/mov x17, #0/'
mutate block_undersized libsystem_tlv.c 's/malloc(im->total ? im->total : 1)/malloc(im->total - 8)/'
mutate align_check_lax libsystem_tlv.c 's/s->align > 4/s->align > 5/'
mutate image_limit_33 libsystem_tlv.c 's/MAX_IMAGES = 32/MAX_IMAGES = 33/'
mutate image_limit_31 libsystem_tlv.c 's/MAX_IMAGES = 32/MAX_IMAGES = 31/'
mutate image_limit_unchecked libsystem_tlv.c 's/if (nimages == MAX_IMAGES) die(.*/(void)0;/'
mutate thunk_x16_clobbered libsystem_tlv.s 's/ldp x15, x16, \[sp, #128\]/ldr x15, [sp, #128]\
\tmov x16, #0/'
mutate thunk_v8_clobbered libsystem_tlv.s 's/ldp q8, q9, \[sp, #544\]/movi v8.16b, #0\
\tldr q9, [sp, #560]/'
mutate thunk_v12_high_half libsystem_tlv.s 's/ldp q12, q13, \[sp, #608\]/ldr q12, [sp, #608]\
\tmov v12.d[1], xzr\
\tldr q13, [sp, #624]/'
mutate v15_not_saved libsystem_tlv.s 's/stp q14, q15, \[sp, #640\]/stp q14, q14, [sp, #640]/'
mutate thunk_x1_clobbered libsystem_tlv.s 's/ldp x1, x2, \[sp, #16\]/ldr x2, [sp, #24]\
\tmov x1, #0/'
echo "tlv PASS"

#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Thread-local variables (exe, linked dylib, dlopen'ed dylib) through the ported dyld and our libSystem, diffed against the host, a register
# check of the thunk, and mutation probes. Needs run.sh's $OUT/test/{launch,dyld}. Env: OUT, MUSL. Prints "tlv PASS".
set -euo pipefail
exec 3>&2 # the kill check reports here: mutation runs redirect stderr
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/dyld/out}"
T="$OUT/test"
D="$OUT/tlv" # copies of signed files are removed first, everything else is overwritten
LS="$REPO/src/startup/mldr/macos/libsystem"
export LS_TEST_HOOKS=1 # the probes below use the test-only exports
export MUSL="${MUSL:-$REPO/build-macos/musl}"
[ -x "$T/launch" ] && [ -x "$T/dyld" ] || { echo "FAIL: $T/launch and $T/dyld are missing; run run.sh"; exit 2; }
limit() { perl -e 'alarm 30; exec @ARGV' -- "$@"; }
mkdir -p "$D/ls" "$D/root/usr/lib" "$D/root/app/lib" "$D/ref/lib" "$D/work"
R="$(cd "$D/root" && pwd -P)"; REF="$(cd "$D/ref" && pwd -P)"
sign() { codesign -s - -f "$@" 2> /dev/null; }

# --- build: the private libSystem, two dylibs with thread-local variables, the guest; the same sources for the host
"$LS/build.sh" "$LS" "$D/ls"
rm -f "$R/usr/lib/libSystem.B.dylib"; cp "$D/ls/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
RES="$(clang -print-resource-dir)/include"
OLCF=(-arch arm64 -O2 -fno-stack-protector -ffreestanding -fno-builtin -nostdlib)
for l in TL:tlv_lib TD:tlv_dyn; do
	clang "${OLCF[@]}" -dynamiclib -Wl,-no_fixup_chains -Wl,-not_for_dyld_shared_cache -install_name "/app/lib/lib${l%%:*}.dylib" -L"$D/ls" -lSystem "$HERE/${l##*:}.c" -o "$R/app/lib/lib${l%%:*}.dylib"
	clang -arch arm64 -O2 -dynamiclib -install_name "$REF/lib/lib${l%%:*}.dylib" "$HERE/${l##*:}.c" -o "$REF/lib/lib${l%%:*}.dylib"
done
clang -arch arm64 -O2 -Wall -nostdinc -isystem "$LS/libc/include" -isystem "$RES" -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -L"$D/ls" -lSystem \
	"$HERE/tlv_main.c" "$HERE/tlv_regs.s" "$R/app/lib/libTL.dylib" -o "$R/app/tlv_main"
clang -arch arm64 -O2 -Wall "$HERE/tlv_main.c" "$HERE/tlv_regs.s" "$REF/lib/libTL.dylib" -o "$REF/tlv_main"
clang -arch arm64 -O2 -Wall -DGUEST -nostdinc -isystem "$LS/libc/include" -isystem "$RES" -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -L"$D/ls" -lSystem \
	"$HERE/tlv_threads.c" "$R/app/lib/libTL.dylib" -o "$R/app/tlv_threads"
clang -arch arm64 -O2 -Wall "$HERE/tlv_threads.c" "$REF/lib/libTL.dylib" -o "$REF/tlv_threads"
sign "$R/app/lib/libTL.dylib" "$R/app/lib/libTD.dylib" "$R/app/tlv_main" "$R/app/tlv_threads" "$REF/lib/libTL.dylib" "$REF/lib/libTD.dylib" "$REF/tlv_main" "$REF/tlv_threads"
# edge guests (ours only): a template one byte past a heap class, a 32-aligned variable, and 40 dlopen'ed dylibs that carry variables
for g in tlv_edge tlv_align; do
	clang -arch arm64 -O2 -Wall -nostdinc -isystem "$LS/libc/include" -isystem "$RES" -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -L"$D/ls" -lSystem "$HERE/$g.c" -o "$R/app/$g"
	sign "$R/app/$g"
done
for i in $(seq 0 39); do
	clang "${OLCF[@]}" -dynamiclib -Wl,-no_fixup_chains -Wl,-not_for_dyld_shared_cache -install_name "/app/lib/libM$i.dylib" -DFN=m_get_$i -DVAL=$((i + 1)) -L"$D/ls" -lSystem "$HERE/tlv_many_lib.c" -o "$R/app/lib/libM$i.dylib"
	sign "$R/app/lib/libM$i.dylib"
done
clang -arch arm64 -O2 -nostdinc -isystem "$LS/libc/include" -isystem "$RES" -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -L"$D/ls" -lSystem "$HERE/tlv_many.c" -o "$R/app/tlv_many"
sign "$R/app/tlv_many"
otool -l "$R/app/tlv_main" | grep -q "S_THREAD_LOCAL_VARIABLES\|sectname __thread_vars" || { echo "FAIL: the guest has no thread-local variables"; exit 1; }
echo "ok: built the private root (libSystem, libTL, libTD, tlv_main with __thread_vars) and the host reference from the same sources"

rc=0
run_ours() { local root="$1"; shift; rc=0; (cd "$D/work" && limit env -i "$T/launch" --root "$root" "$T/dyld" "$root/app/tlv_main" "$@" < /dev/null > "$D/ours.out" 2> "$D/ours.err") || rc=$?; [ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict" >&3; exit 6; }; }
run_ours_prog() { local root="$1" prog="$2"; shift 2; rc=0; (cd "$D/work" && limit env -i "$T/launch" --root "$root" "$T/dyld" "$root/app/$prog" "$@" < /dev/null > "$D/ours.out" 2> "$D/ours.err") || rc=$?; [ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict" >&3; exit 6; }; }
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
	run_threads "$root" || return 1
	return 0
}
run_threads() { # the threaded variables against the host, and the heap bound over 500 threads
	local root="$1"
	run_ours_prog "$root" tlv_threads /app/lib; local ro=$rc
	rc=0; (cd "$D/work" && limit env -i "$REF/tlv_threads" "$REF/lib" < /dev/null > "$D/ref.out" 2> "$D/ref.err") || rc=$?
	[ "$ro" = 0 ] && [ "$rc" = 0 ] && cmp -s "$D/ours.out" "$D/ref.out" && [ "$(grep -c "of 8" "$D/ours.out")" = 2 ] && ! grep -q " [0-7] of 8" "$D/ours.out" || { echo "tlv_threads: rc ours=$ro host=$rc:"; diff "$D/ref.out" "$D/ours.out" | head -6; return 1; }
	run_ours_prog "$root" tlv_threads /app/lib leak; [ "$rc" = 0 ] && [ "$(cat "$D/ours.out")" = "heap bounded over 500 threads: yes" ] || { echo "tlv_threads leak: rc=$rc $(cat "$D/ours.out") $(head -c 200 "$D/ours.err")"; return 1; }
	return 0
}
run_edge() { # ours-only guests; each run leaves its output in $D/ours.*
	local root="$1"
	run_ours_prog "$root" tlv_edge; [ "$rc" = 0 ] && [ "$(cat "$D/ours.out")" = "storage holds the template: yes" ] || { echo "tlv_edge: rc=$rc $(cat "$D/ours.out")"; return 1; }
	run_ours_prog "$root" tlv_align; [ "$rc" = 0 ] && [ "$(cat "$D/ours.out")" = "aligned: yes yes" ] || { echo "tlv_align: rc=$rc $(cat "$D/ours.out") $(head -c 200 "$D/ours.err")"; return 1; }
	run_ours_prog "$root" tlv_many 32; [ "$rc" = 0 ] && [ "$(cat "$D/ours.out")" = "sum 528" ] || { echo "many32: rc=$rc $(cat "$D/ours.out") $(head -c 200 "$D/ours.err")"; return 1; }
	run_ours_prog "$root" tlv_many 40; [ "$rc" = 0 ] && [ "$(cat "$D/ours.out")" = "sum 820" ] || { echo "many40: rc=$rc $(cat "$D/ours.out") $(head -c 200 "$D/ours.err")"; return 1; }
	return 0
}
echo "== differential: ours against the host"
check_all "$R" || die "the differential run"
echo "ok: __thread variables (initialised, zero filled, array, a rebased pointer in the template) in the program, in a linked dylib and in a dlopen'ed dylib: identical stdout to the host"
echo "ok: _tlv_atexit destructors run newest first before the atexit handlers, on main's return (status 4) and on exit(3): same stdout and status as the host"
echo "ok: the block holds a template one byte past a heap class, variables aligned to 32 and 4096 are, and 40 dlopen'ed images with variables work (sum 820)"
echo "ok: 8 threads see fresh initialisers, keep their own values (program, linked and dlopen'ed dylib), run _tlv_atexit destructors on their own thread newest first, and leave the main thread's values: same stdout as the host; 500 threads leave the heap bounded"
echo "ok: the thunk preserves x1-x17 (x16, x17 are scratch in the platform ABI; ours keeps them anyway) and all 128 bits of v0-v31 (sentinel check, ours only)"

echo "== mutation probes (each breaks one piece of the TLV runtime and the suite must notice)"
mutate() { # name file sed-expression
	local name="$1" file="$2" expr="$3" M="$D/mut/$1"
	mkdir -p "$M/src" "$M/out" "$M/root/usr/lib" "$M/root/app"
	cp "$LS"/*.s "$LS"/*.c "$LS"/*.h "$LS"/*.tbd "$LS"/test_hooks.txt "$LS"/strip_dep.py "$LS"/tbd_symbols.py "$LS"/build.sh "$M/src/"
	cp -R "$LS/libc/." "$M/src/libc/"
	cp "$M/src/$file" "$M/src/$file.orig"
	sed -i '' -e "$expr" "$M/src/$file"
	cmp -s "$M/src/$file" "$M/src/$file.orig" && { echo "FAIL: mutation $name changed nothing"; exit 1; }
	"$M/src/build.sh" "$M/src" "$M/out"
	rm -f "$M/root/usr/lib/libSystem.B.dylib"; cp "$M/out/libSystem.B.dylib" "$M/root/usr/lib/"
	rm -rf "$M/root/app"; cp -R "$R/app/." "$M/root/app/"
	if check_all "$(cd "$M/root" && pwd -P)" > "$D/mut/$name.log" 2>&1; then echo "FAIL: mutation '$name' survived the suite"; exit 1; fi
	echo "ok: mutation '$name' is caught ($(head -1 "$D/mut/$name.log" | cut -c1-110))"
}
mkdir -p "$D/mut"
mutate offset_ignored libsystem_tlv.c 's/return block + d->offset;/return block;/'
mutate template_not_copied libsystem_tlv.c '/^\t\tmemcpy(block, im->tmpl, im->init);/d'
mutate bss_not_zeroed libsystem_tlv.c '/^\t\tmemset(block + im->init, 0/d'
mutate init_tail_lost libsystem_tlv.c 's/im->init = e.init_end > e.lo ? e.init_end - e.lo : 0;/im->init = e.init_end > e.lo ? e.init_end - e.lo - 8 : 0;/'
mutate key_shared libsystem_tlv.c 's/d\[n\].key = key;/d[n].key = 0;/'
mutate hook_not_registered libsystem_tlv.c 's/^__attribute__((visibility("hidden"))) void libsystem_tlv_init(void) { .*/__attribute__((visibility("hidden"))) void libsystem_tlv_init(void) {}/'
mutate third_image_skipped libsystem_tlv.c 's/^\tif (nimages == CHUNK \* CHUNKS)/\tif (nimages >= 2) return;\n&/'
mutate dtors_fifo libsystem_tlv.c 's/d->fn = fn; d->arg = arg; d->next = st->dtors;/d->fn = fn; d->arg = arg; d->next = 0; { struct tlv_dtor **q = \&st->dtors; while (*q) q = \&(*q)->next; *q = d; return; }/'
mutate dtors_not_run libsystem_dyld.c '/^\tlibsystem_tlv_run_dtors();$/d'
mutate dtors_after_atexit libsystem_dyld.c 's/^\tlibsystem_tlv_run_dtors();$/\t(void)0;/;s/^\t__stdio_exit();$/\tlibsystem_tlv_run_dtors();\n&/'
mutate thunk_not_installed libsystem_tlv.c 's/d\[n\].thunk = (void (\*)(void \*))tlv_get_addr;/d[n].thunk = d[n].thunk;/'
mutate thunk_q0_clobbered libsystem_tlv.s '/ldp q0, q1, \[sp, #160\]/d'
mutate thunk_q31_clobbered libsystem_tlv.s 's/ldp q30, q31, \[sp, #512\]/ldr q30, [sp, #512]\
\tmovi v31.16b, #0/'
mutate thunk_x8_clobbered libsystem_tlv.s 's/ldp x7, x8, \[sp, #64\]/ldr x7, [sp, #64]\
\tmov x8, #0/'
mutate thunk_x17_clobbered libsystem_tlv.s 's/ldr x17, \[sp, #144\]/mov x17, #0/'
mutate block_undersized libsystem_tlv.c 's/malloc(im->total + im->align + 16)/malloc(im->total - 8)/'
mutate align_ignored libsystem_tlv.c 's/im->align = e.align;/im->align = 16;/'
mutate image_table_fixed_32 libsystem_tlv.c 's/CHUNKS = 128/CHUNKS = 1/'
mutate thunk_x16_clobbered libsystem_tlv.s 's/ldp x15, x16, \[sp, #128\]/ldr x15, [sp, #128]\
\tmov x16, #0/'
mutate thunk_v8_clobbered libsystem_tlv.s 's/ldp q8, q9, \[sp, #544\]/movi v8.16b, #0\
\tldr q9, [sp, #560]/'
mutate thunk_v12_high_half libsystem_tlv.s 's/ldp q12, q13, \[sp, #608\]/ldr q12, [sp, #608]\
\tmov v12.d[1], xzr\
\tldr q13, [sp, #624]/'
mutate v15_not_saved libsystem_tlv.s 's/stp q14, q15, \[sp, #640\]/stp q14, q14, [sp, #640]/'
mutate blocks_shared libsystem_tlv.c 's/struct tlv_state \*st = libsystem_tlv_state();/static struct tlv_state shared_st; struct tlv_state *st = \&shared_st;/'
mutate dtors_global libsystem_tlv.c '1s/^/static unsigned long gdt[3];\n/;/^void _tlv_atexit/,/^__attribute__((visibility("hidden"))) void libsystem_tlv_thread_exit/s/struct tlv_state \*st = libsystem_tlv_state();/struct tlv_state *st = (struct tlv_state *)gdt;/'
mutate blocks_not_freed libsystem_tlv.c 's/^\t\tif (st->blocks\[i\]) free.*/\t\t(void)0;/'
mutate thunk_x1_clobbered libsystem_tlv.s 's/ldp x1, x2, \[sp, #16\]/ldr x2, [sp, #24]\
\tmov x1, #0/'
echo "tlv PASS"

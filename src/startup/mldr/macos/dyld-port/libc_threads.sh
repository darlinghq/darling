#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The private libc under four threads: heap (malloc, calloc, realloc), fopen and fclose, stdio lines into a pipe, per-thread errno; mutation probes. Needs run.sh's $OUT/test.
# Env: OUT, MUSL. Prints "libc_threads PASS".
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/dyld/out}"
T="$OUT/test"
D="$OUT/libc_threads" # only ever written, never deleted
LS="$REPO/src/startup/mldr/macos/libsystem"
export MUSL="${MUSL:-$REPO/build-macos/musl}"
[ -x "$T/launch" ] && [ -x "$T/dyld" ] || { echo "FAIL: $T/launch and $T/dyld are missing; run run.sh"; exit 2; }
limit() { perl -e 'alarm 60; exec @ARGV' -- "$@"; }
mkdir -p "$D/ls" "$D/root/usr/lib" "$D/root/app" "$D/work" "$D/mut"
R="$(cd "$D/root" && pwd -P)"
RES="$(clang -print-resource-dir)/include"
"$LS/build.sh" "$LS" "$D/ls"
rm -f "$R/usr/lib/libSystem.B.dylib"; cp "$D/ls/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib"
clang -arch arm64 -O2 -Wall -nostdinc -isystem "$LS/libc/include" -isystem "$RES" -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -L"$LS" -lSystem "$HERE/thr_libc.c" -o "$R/app/thr_libc"
codesign -s - -f "$R/app/thr_libc" 2> /dev/null
rc=0
run() { local root="$1"; shift; rc=0; (cd "$D/work" && limit env -i "$T/launch" --root "$root" "$T/dyld" "$root/app/thr_libc" "$@" < /dev/null > "$D/out" 2> "$D/err") || rc=$?; }
check_all() { # root: nonzero on the first failed check
	local root="$1" m
	for m in malloc resize files errno; do
		run "$root" "$m"
		[ "$rc" = 0 ] && [ "$(cat "$D/out")" = "$m: 0 bad, main errno 77" ] || { echo "$m: rc=$rc $(head -c 150 "$D/out") $(head -c 150 "$D/err")"; return 1; }
	done
	run "$root" printf
	[ "$rc" = 0 ] && [ "$(grep -c . "$D/out")" = 4000 ] || { echo "printf: rc=$rc lines $(grep -c . "$D/out")"; return 1; }
	[ "$(grep -Ec '^T[0-3] line [0-9]+ \.{32}$' "$D/out")" = 4000 ] || { echo "printf: a line is torn: $(grep -Evm1 '^T[0-3] line [0-9]+ \.{32}$' "$D/out")"; return 1; }
	[ "$(sort -u "$D/out" | wc -l | tr -d ' ')" = 4000 ] || { echo "printf: a line is missing or doubled"; return 1; }
	run "$root" putc
	[ "$rc" = 0 ] && [ "$(tr -cd x < "$D/out" | wc -c | tr -d ' ')" = 2000 ] && [ "$(tr -d x < "$D/out" | grep -Ec '^T[02] line [0-9]+ \.{32}$')" = 2000 ] || { echo "putc: rc=$rc x=$(tr -cd x < "$D/out" | wc -c) lines=$(tr -d x < "$D/out" | grep -Ec '^T[02] line [0-9]+ \.{32}$')"; return 1; }
}
echo "== four threads"
check_all "$R" || { echo "FAIL: $(check_all "$R" 2>&1 | head -3)"; exit 1; }
echo "ok: 4 threads x 100k malloc/free and calloc/realloc/free keep their blocks intact, 4 x 300 rounds of fopen/fclose/fflush(0) keep their files, errno stays one value per thread (main's too), 4 x 1000 printf lines arrive whole, once each, and putc beside printf on one stream loses nothing"

echo "== mutation probes (a racy probe must fail in at least one of 20 runs)"
gmutate() { # name file sed-expression
	local M="$D/mut/$1"
	mkdir -p "$M/src" "$M/out" "$M/root/usr/lib" "$M/root/app"
	cp "$LS"/*.s "$LS"/*.c "$LS"/*.h "$LS"/*.tbd "$LS"/test_hooks.txt "$LS"/strip_dep.py "$LS"/tbd_symbols.py "$LS"/build.sh "$M/src/"
	cp -R "$LS/libc/." "$M/src/libc/"
	cp "$M/src/$2" "$M/src/$2.orig"
	sed -i '' -e "$3" "$M/src/$2"
	cmp -s "$M/src/$2" "$M/src/$2.orig" && { echo "FAIL: mutation $1 changed nothing"; exit 1; }
	"$M/src/build.sh" "$M/src" "$M/out"
	rm -f "$M/root/usr/lib/libSystem.B.dylib"; cp "$M/out/libSystem.B.dylib" "$M/root/usr/lib/"; rm -f "$M/root/app/thr_libc"; cp -R "$R/app/." "$M/root/app/"
	local root n; root="$(cd "$M/root" && pwd -P)"
	for n in $(seq 1 20); do check_all "$root" > "$D/mut/$1.log" 2>&1 || { grep -q 'rc=137' "$D/mut/$1.log" && { echo "FAIL: mutation $1: a run was killed (rc=137), a test error"; exit 1; }; echo "ok: mutation '$1' is caught in run $n ($(head -1 "$D/mut/$1.log" | cut -c1-100))"; return; }; done
	echo "FAIL: mutation '$1' survived 20 runs"; exit 1
}
gmutate heap_lock_removed libsystem_malloc.c 's/^\tlibsystem_lock(&heap_lock);//;s/^\tlibsystem_unlock(&heap_lock);//'
gmutate calloc_not_zeroed libsystem_malloc.c 's/^\(\tif (((struct blk \*)p - 1)->state != ST_BIG) \)memset(p, 0, total);/\1(void)0;/'
gmutate realloc_drops_bytes libsystem_malloc.c 's/^\tmemcpy(q, p, have < n ? have : n);//'
gmutate stream_list_unlocked libc/glue/glue.c 's/libsystem_lock(&ofl_lock_word); return/(void)ofl_lock_word; return/;s/{ libsystem_unlock(&ofl_lock_word); }/{}/'
gmutate errno_shared libsystem_thread.c 's/^\treturn t ? &t->err : &fallback_errno;/\treturn \&fallback_errno;/'
gmutate stdio_locks_off libc/glue/glue.c 's/^int __lockfile(FILE \*f)$/int __lockfile_unused(FILE *f)/;s/^void __unlockfile(FILE \*f)$/void __unlockfile_unused(FILE *f)/;s/^void __ofl_unlock(void) { libsystem_unlock(&ofl_lock_word); }/&\nint __lockfile(FILE *f) { (void)f; return 0; }\nvoid __unlockfile(FILE *f) { (void)f; }/'
gmutate putc_thread_pointer libc/shim/pthread_impl.h 's/^#define __pthread_self.*/#include_next "pthread_impl.h"/'
echo "libc_threads PASS"

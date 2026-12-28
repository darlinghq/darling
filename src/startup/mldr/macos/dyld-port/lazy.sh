#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Lazy binding, initializers and exit handlers through the ported dyld and our libSystem, a host unit test of its helpers, and mutation probes.
# Needs run.sh's $OUT/test/launch and $OUT/test/dyld (run.sh calls this last). Env: OUT. Prints "lazy PASS".
set -euo pipefail
exec 3>&2 # the kill check reports here: mutation runs redirect stderr
HERE="$(cd "$(dirname "$0")" && pwd)"
. "$HERE/../host/host_arch.sh"
REPO="$(cd "$HERE/../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/dyld/out}"
T="$OUT/test"
D="$OUT/lazy" # copies of signed files are removed first, everything else is overwritten
LS="$REPO/src/startup/mldr/macos/libsystem"
export MUSL="${MUSL:-$REPO/build-macos/musl}" # the C library sources build.sh compiles in (fetched once, pinned)
[ -x "$T/launch" ] && [ -x "$T/dyld" ] || { echo "FAIL: $T/launch and $T/dyld are missing; run run.sh"; exit 2; }
limit() { perl -e 'alarm 20; exec @ARGV' -- "$@"; }
mkdir -p "$D/ls" "$D/n" "$D/root/usr/lib" "$D/root/app/lib"
R="$(cd "$D/root" && pwd -P)"

# --- build: the private libSystem, one dylib, and the guests (default linking apart from the fixup format: lazy stubs)
"$LS/build.sh" "$LS" "$D/ls"
rm -f "$R/usr/lib/libSystem.B.dylib"; cp "$D/ls/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
LCF=(-arch arm64 -O1 -fno-stack-protector -ffreestanding -fno-builtin -nostdlib)
LAZY=(-Wl,-no_fixup_chains -L"$LS" -lSystem)
sign() { codesign -s - -f "$@" 2> /dev/null; }
dylib() { # out install_name src
	clang "${LCF[@]}" -dynamiclib -Wl,-no_fixup_chains -Wl,-not_for_dyld_shared_cache -install_name "$2" -L"$LS" -lSystem "$3" -o "$1"; sign "$1"
}
guest() { # out libs... (the source is the first of "$@" after the libs: pass src last)
	local out="$1"; shift
	clang "${LCF[@]}" -Wl,-e,_main "${LAZY[@]}" "$@" -o "$out"; sign "$out"
}
dylib "$R/app/lib/libL.dylib" @executable_path/lib/libL.dylib "$HERE/lazy_lib.c"
dylib "$R/app/lib/libI.dylib" @executable_path/lib/libI.dylib "$HERE/lazy_init_lib.c"
guest "$R/app/regs" "$R/app/lib/libL.dylib" "$HERE/lazy_main.c"
guest "$R/app/init" "$R/app/lib/libI.dylib" "$HERE/lazy_init_main.c"
guest "$R/app/hello" "$REPO/tests/mldr/macos/libsystem_hello.c"
# a link-time stub that promises a function libSystem lacks, for the symbol-not-found case
sed 's/symbols:         \[ dyld_stub_binder,/symbols:         [ dyld_stub_binder, _not_there,/' "$LS/libSystem.tbd" > "$D/n/libSystem.tbd"
grep -q _not_there "$D/n/libSystem.tbd" || { echo "FAIL: could not add _not_there to the stub"; exit 1; }
clang "${LCF[@]}" -Wl,-e,_main -Wl,-no_fixup_chains -L"$D/n" -lSystem "$HERE/lazy_missing.c" -o "$R/app/missing"; sign "$R/app/missing"
for g in regs init hello missing; do
	otool -l "$R/app/$g" | grep -q "section_start\|sectname __la_symbol_ptr" || { echo "FAIL: $g has no lazy pointers"; exit 1; }
done
echo "ok: built the private root with lazy guests ($(find "$R" -type f | wc -l | tr -d ' ') files)"

# --- run helpers
rc=0
go() { # root prog args...: rc, $D/out, $D/err
	local root="$1" prog="$2"; shift 2; rc=0
	limit env DEPS_TEST=1 ${XENV[@]+"${XENV[@]}"} "$T/launch" --root "$root" "$T/dyld" "$prog" "$@" > "$D/out" 2> "$D/err" || rc=$?
	[ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict" >&3; exit 6; }
}
XENV=()
die() { echo "FAIL: $*"; echo "--- rc=$rc"; echo "--- stdout"; cat "$D/out"; echo "--- stderr"; cat "$D/err"; exit 1; }
out_is() { [ "$(cat "$D/out")" = "$1" ]; }

check_all() { # root, label: the whole positive suite against one root; returns nonzero on the first failed check (no exit)
	local root="$1"
	go "$root" "$root/app/hello" 0 5; [ "$rc" = 5 ] && out_is "hello from the guest" || { echo "hello: rc=$rc"; return 1; }
	go "$root" "$root/app/regs"; [ "$rc" = 0 ] && out_is "lazy ok" || { echo "regs: rc=$rc"; return 1; }
	local want; want="$(printf 'lib ctor\nctor A\nctor B\nmain\nexit h2\nexit h1\nexit h0')"
	go "$root" "$root/app/init"; [ "$rc" = 4 ] && out_is "$want" || { echo "init (main returns): rc=$rc"; return 1; }
	go "$root" "$root/app/init" 3; [ "$rc" = 3 ] && out_is "$want" || { echo "init (exit): rc=$rc"; return 1; }
	return 0
}

echo "== lazy binding"
go "$R" "$R/app/hello" 0 5; [ "$rc" = 5 ] && out_is "hello from the guest" || die "lazy hello"
echo "ok: a guest with default lazy stubs reaches libSystem (write, getpid, nanosleep, exit) and exits with its status"
go "$R" "$R/app/regs"; [ "$rc" = 0 ] && out_is "lazy ok" || die "register and patch checks"
echo "ok: the first call into a dylib and into libSystem goes through dyld_stub_binder with all argument registers intact, patches one pointer, and later calls leave it alone"
XENV=(GUEST_DYLD_PRINT_BINDINGS=1); go "$R" "$R/app/regs"; [ "$rc" = 0 ] && out_is "lazy ok" || die "print bindings"
for s in l_mix l_big; do
	n=$(grep -c "lazy.*_$s\b" "$D/err" || true)
	[ "$n" = 1 ] || die "dyld's log shows $n lazy binds of $s, want exactly 1"
done
echo "ok: dyld's own bind log shows one lazy bind each for l_mix (called twice) and l_big"
XENV=()
go "$R" "$R/app/missing"
[ "$rc" != 0 ] && [ "$(cat "$D/out")" = before ] && grep -q "Symbol not found: _not_there" "$D/err" && grep -q "Expected in: .*libSystem.B.dylib" "$D/err" || die "missing symbol at lazy bind"
echo "ok: a lazy symbol libSystem lacks fails at the first call with dyld's 'Symbol not found' (status $rc), after the guest printed 'before'"

echo "== initializers and exit handlers"
want="$(printf 'lib ctor\nctor A\nctor B\nmain\nexit h2\nexit h1\nexit h0')"
go "$R" "$R/app/init"; [ "$rc" = 4 ] && out_is "$want" || die "init, main returns"
echo "ok: the library's constructor, then the program's in order, then main; main's return runs the handlers newest first and exits with main's status"
go "$R" "$R/app/init" 3; [ "$rc" = 3 ] && out_is "$want" || die "init, exit(3)"
echo "ok: exit(3) from main runs the same handlers and exits 3"
XENV=(GUEST_DYLD_PRINT_LIBRARIES=1); go "$R" "$R/app/hello" 0; [ "$rc" = 0 ] || die "print libraries"
[ "$(sed -n 's/^dyld: loaded: <[0-9A-F-]*> //p' "$D/err" | sort | tr '\n' ' ')" = "$R/app/hello $R/usr/lib/libSystem.B.dylib " ] || die "lazy guest loaded something besides itself and the root's libSystem"
echo "ok: the lazy guest still loads only itself and the root's libSystem (the host-leak negatives of deps.sh run on the same dyld)"
XENV=()

echo "== helper table unit test (host)"
unit() { clang -arch arm64 -O1 -Wno-everything "$1" -o "$2" && "$2"; }
unit "$HERE/lazy_unit.c" "$D/lazy_unit" || { echo "FAIL: unit test"; exit 1; }
echo "ok: heap (huge requests fail), dlerror buffer, pthread keys, vm_alloc, mmap, isLaunchdOwned, cxa_finalize by dso and by range, finalize order, each called through the table"
binder_unit() { # libsystem.s outdir: cut the binder block out, link it with lazy_binder.c, run it
	mkdir -p "$2"
	sed -n '/^\.globl dyld_stub_binder$/,/^\tbr x17$/p' "$1" > "$2/binder.s"
	[ -s "$2/binder.s" ] && clang -arch arm64 -Wno-everything "$HERE/lazy_binder.c" "$2/binder.s" -o "$2/lazy_binder" && "$2/lazy_binder"
}
binder_unit "$LS/libsystem.s" "$D/bu" > "$D/bu.log" 2>&1 || { echo "FAIL: binder unit test"; cat "$D/bu.log"; exit 1; }
echo "ok: the binder alone restores x0-x8 and q0-q7 after a resolver that clobbers them, and jumps to the target with sp restored"
echo "== mutation probes (each breaks one piece of libSystem and the suite must notice)"
check_all "$R" || die "the unmutated suite fails"
mutate() { # name file sed-expression: a libSystem built from a mutated copy, run against the same guests
	local name="$1" file="$2" expr="$3" M="$D/mut/$1"
	mkdir -p "$M/src" "$M/out" "$M/root/usr/lib"
	cp "$LS"/*.s "$LS"/*.c "$LS"/*.h "$LS"/*.tbd "$LS"/test_hooks.txt "$LS"/strip_dep.py "$LS"/tbd_symbols.py "$LS"/build.sh "$M/src/"
	cp -R "$LS/libc/." "$M/src/libc/"
	cp "$M/src/$file" "$M/src/$file.orig"
	sed -i '' -e "$expr" "$M/src/$file"
	cmp -s "$M/src/$file" "$M/src/$file.orig" && { echo "FAIL: mutation $name changed nothing"; exit 1; }
	if [ "${4:-}" = binder ]; then
		mkdir -p "$M/b"; clang -arch "$HOST_ARCH" -Wno-everything -c "$M/src/libsystem.s" -o "$M/b/libsystem.o" || { echo "FAIL: mutation $name does not build"; exit 1; }
		if binder_unit "$M/src/libsystem.s" "$M/b" > "$D/mut/$name.log" 2>&1; then echo "FAIL: mutation '$name' survived the binder unit test"; exit 1; fi
		echo "ok: mutation '$name' is caught by the binder unit test ($(tail -1 "$D/mut/$name.log"))"; return
	fi
	"$M/src/build.sh" "$M/src" "$M/out"
	rm -f "$M/root/usr/lib/libSystem.B.dylib"; cp "$M/out/libSystem.B.dylib" "$M/root/usr/lib/"
	rm -rf "$M/root/app"; mkdir -p "$M/root/app"; cp -R "$R/app/." "$M/root/app/"
	local mr; mr="$(cd "$M/root" && pwd -P)"
	# guests carry no root path, so the mutated root is a copy of the guests next to the mutated libSystem
	if [ "${4:-}" = unit ]; then
		cp "$HERE/lazy_unit.c" "$M/src/"; sed -i '' 's|../libsystem/libsystem_|libsystem_|' "$M/src/lazy_unit.c"
		clang -arch "$HOST_ARCH" -O1 -Wno-everything -c "$M/src/lazy_unit.c" -o "$M/unit.o" || { echo "FAIL: mutation $name does not build"; exit 1; }
		if unit "$M/src/lazy_unit.c" "$M/unit" > "$D/mut/$name.log" 2>&1; then echo "FAIL: mutation '$name' survived the unit test"; exit 1; fi
		echo "ok: mutation '$name' is caught by the unit test ($(head -1 "$D/mut/$name.log"))"; return
	fi
	if check_all "$mr" > "$D/mut/$name.log" 2>&1; then echo "FAIL: mutation '$name' survived the suite"; exit 1; fi
	echo "ok: mutation '$name' is caught ($(head -1 "$D/mut/$name.log"))"
}
mkdir -p "$D/mut"
mutate binder_x1 libsystem.s 's/^\tldp x0, x1, \[sp, #144\]$/\tldp x0, x2, [sp, #144]/'
mutate binder_args_swapped libsystem.s 's/^\tldp x1, x0, \[sp, #224\]$/\tldp x0, x1, [sp, #224]/'
mutate binder_result libsystem.s 's/^\tmov x17, x0$/\tmov x17, x1/'
mutate binder_q_not_saved libsystem.s '/^\tstp q[0-7], q[0-7], /d'
mutate binder_q3 libsystem.s 's/^\tldp q2, q3, \[sp, #48\]$/\tldp q2, q3, [sp, #80]/'
mutate binder_x8 libsystem.s 's/^\tldr x8, \[sp, #208\]$/\tldr x8, [sp, #200]/'
mutate binder_pop libsystem.s 's/^\tadd sp, sp, #240$/\tadd sp, sp, #224/'
mutate binder_q23_not_restored libsystem.s '/^\tldp q2, q3, /d' binder
mutate binder_q_not_restored libsystem.s '/^\tldp q[0-7], q[0-7], /d' binder
mutate binder_x8_not_restored libsystem.s '/^\tldr x8, /d' binder
mutate binder_x_not_restored libsystem.s '/^\tldp x[0-7], x[0-7], \[sp, #1[4-9]/d' binder
mutate no_register libsystem_dyld.c 's/^\treg(&helpers);$/\t(void)reg;/'
mutate atexit_fifo libsystem_dyld.c 's/h->next = handlers;$/h->next = 0; { struct handler **t = \&handlers; while (*t) t = \&(*t)->next; *t = h; return 0; }/'
mutate glue_skips_exit libsystem_dyld.c 's/helpers.start_glue = (void \*)exit;/helpers.start_glue = (void *)_exit;/'
mutate cxa_atexit_helper libsystem_dyld.c 's/helpers.cxa_atexit = __cxa_atexit;/helpers.cxa_atexit = 0;/'
mutate exit_no_handlers libsystem_dyld.c 's/^\trun_handlers(match_all, 0);$/\t(void)match_all;/'
mutate malloc_wraps libsystem_malloc.c 's/^\tif (n > MALLOC_MAX_REQ).*$/\t(void)0;/' unit
mutate malloc_misaligned libsystem_malloc.c 's/\*rounded = (need + 15) \& ~(size_t)15;/*rounded = (need + 7) \& ~(size_t)7;/' unit
mutate cxa_finalize_helper libsystem_dyld.c 's/helpers.cxa_finalize = __cxa_finalize;/helpers.cxa_finalize = 0;/' unit
mutate finalize_ranges_ignored libsystem_dyld.c 's/^\trun_handlers(match_range, &rs);$/\t(void)rs;/' unit
mutate binder_q0_as_d libsystem.s 's/^\tldp q0, q1, \[sp, #16\]$/\tldr q0, [sp, #16]\
\tldr d1, [sp, #32]/'
mutate binder_q3_as_d libsystem.s 's/^\tldp q2, q3, \[sp, #48\]$/\tldr q2, [sp, #48]\
\tldr d3, [sp, #64]/'
mutate binder_q7_as_d libsystem.s 's/^\tldp q6, q7, \[sp, #112\]$/\tldr q6, [sp, #112]\
\tldr d7, [sp, #128]/'
mutate no_slot libsystem_dyld.c 's/section("__DATA,__dyld")/section("__DATA,__dyl")/'
echo "lazy PASS"

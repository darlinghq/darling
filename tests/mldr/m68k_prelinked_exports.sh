#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# m68k_prelinked_exports.sh OBJECT: what the prelinked engine object may hold. The host executables that link it must not get a second allocator, the C library's
# time zone code, or a JIT; only the m68k_* of emu_m68k.map are visible.
# It starts with a positive check (the file exists and is an object of the engine), and every nm run is checked for its own exit status: a missing or broken object
# must not pass as "nothing found".
obj=${1:-}
fail() { echo "FAIL: $*"; exit 1; }
[ -n "$obj" ] && [ -f "$obj" ] || fail "no object file at '$obj'"
all=$(nm "$obj" 2>&1) || fail "nm cannot read $obj: $all"
def=$(nm -g "$obj" 2>&1) || fail "nm -g cannot read $obj: $def"
und=$(nm -u "$obj" 2>&1) || fail "nm -u cannot read $obj: $und"
printf '%s\n' "$def" | grep -q ' T _m68k_run$' || fail "nm does not list _m68k_run as defined in $obj: it is not the engine object"
# only m68k_* are defined and visible in it
bad=$(printf '%s\n' "$def" | grep ' [TtDdSsBb] ' | grep -v ' _m68k_')
[ -z "$bad" ] || fail "names other than m68k_* are visible: $bad"
# the build has no fallback that asks the C library for the time zone
bad=$(printf '%s\n' "$und" | grep -E '_localtime|_gmtime|_tzset|_ctime|_mktime')
[ -z "$bad" ] || fail "the object calls the C library's time zone code: $bad"
# of the JIT's names only the two that emu_m68k.map exports are there, by name and never by prefix: they answer 0 in a build without the JIT (M68K_JIT is not defined,
# M68kJit::Create returns null). The local helpers m68k_jit::ReadGuest, WriteGuest and SetSr are in plain nm too and are not matched, their names do not start with _m68k_jit.
bad=$(printf '%s\n' "$all" | grep ' _m68k_jit' | grep -vE ' _m68k_jit_(stats|links)$')
[ -z "$bad" ] || fail "a JIT name other than the two allowed: $bad"
bad=$(printf '%s\n' "$all" | grep -Ei 'sljit|M68kJit')
[ -z "$bad" ] || fail "the code generator is in the object: $bad"
echo "PASS: $obj holds only what may be visible"

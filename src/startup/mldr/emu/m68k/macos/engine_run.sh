#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds Moira (submodule src/external/moira) and the Classic 68k engine (src/startup/mldr/emu/m68k) as a dylib, builds
# tests/mldr/m68k_engine.c in window mode against it (the guest's 4 GiB are a window of the host's address space, as nothing
# can be mapped below 4 GiB on arm64 macOS), runs it, then mutation probes that must each fail it. Exit 0 only if the test
# passes and every probe fails. Env: M68K_BUILD (default ./build next to this script; git ignores it only where
# the .gitignore of the former mldr-macos folder has moved here too, so set it to a folder outside the tree until then), ARCH (arm64 or x86_64, default this machine's; x86_64 runs
# under Rosetta 2 on an arm64 Mac), M68K_REQUIRE_SLEEP=1 (fail instead of skipping the ticks clock probe on a machine that never slept).
set -euo pipefail
export LC_ALL=C
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../../../../../.." && pwd)"
. "$ROOT/src/startup/mldr/macos/host/host_arch.sh"
MOIRA="$ROOT/src/external/moira/Moira"
ENGINE="$ROOT/src/startup/mldr/emu/m68k"
TEST="$ROOT/tests/mldr/m68k_engine.c"
SIGNALS="$ROOT/tests/mldr/m68k_engine_signals.c"
CARBON="$ROOT/src/frameworks/CoreServices/src/CarbonCore"
BUILD="${M68K_BUILD:-$HERE/build}"
# the architecture of the engine and the tests: arm64 or x86_64 (the latter runs under Rosetta 2 on an arm64 Mac)
ARCH="${ARCH:-$HOST_ARCH}"
case "$ARCH" in arm64|x86_64) ;; *) echo "engine_run: ARCH is arm64 or x86_64, not '$ARCH'" >&2; exit 2 ;; esac
RUN_TIMEOUT=120
[ -f "$MOIRA/Moira.h" ] || { echo "engine_run: git submodule update --init src/external/moira" >&2; exit 2; }
[ "$(uname -s)" = Darwin ] || { echo "engine_run: this runs on macOS" >&2; exit 2; }
# run_arch ARGS...: runs a built program as ARCH
run_arch() { arch "-$ARCH" "$@"; }
run_arch /usr/bin/true 2>/dev/null || { echo "engine_run: cannot run $ARCH programs here (Rosetta 2 missing?)" >&2; exit 2; }
mkdir -p "$BUILD"
BUILD="$(cd "$BUILD" && pwd)/engine-$ARCH"
mkdir -p "$BUILD"

# Moira's core files, as in its CMakeLists.txt, and the engine's, as in emu/m68k/CMakeLists.txt (darling-m68k-elf).
MOIRA_SRCS="Moira.cpp MoiraCore68000.cpp MoiraCore68010.cpp MoiraCore68020.cpp MoiraDebugger.cpp Cache/Cache.cpp \
FPU/MFloat80.cpp FPU/FpuEnv.cpp FPU/FpuEnvMath.cpp FPU/FpuFormats.cpp FPU/FPU.cpp MMU/MMU030.cpp MMU/MMU040.cpp"
ENGINE_SRCS="emu_m68k.cpp emu_m68k_alloc.cpp emu_m68k_trace.cpp emu_m68k_sane.cpp emu_m68k_sane_dec.cpp emu_m68k_sane_elems.cpp"
# The JIT is built in, as it is in the library on master (CMakeLists.txt: SLJIT from the submodule src/external/sljit, configured by
# sljitConfigPre.h): a context with a window must not get it, and only a build that has it can show that. It may be unable to get
# executable memory at run time (arm64 macOS refuses it without MAP_JIT): the test then sees the engine's line that says so.
SLJIT="$ROOT/src/external/sljit/sljit_src"
[ -f "$SLJIT/sljitLir.c" ] || { echo "engine_run: git submodule update --init src/external/sljit" >&2; exit 2; }
JIT_SRCS="emu_m68k_jit.cpp emu_m68k_jit_emit.cpp"
for family in arith bitfield bits branch extended flow logic move muldiv multi shift sr; do JIT_SRCS="$JIT_SRCS emu_m68k_jit_$family.cpp"; done
ENGINE_SRCS="$ENGINE_SRCS $JIT_SRCS"
# The engine's CMakeLists.txt defines these for Moira and the engine alike (the guest's memory changes behind the CPU, so no
# caches; nothing disassembles). Address errors stay at Moira's default. run.sh at the top level has other DEFS.
DEFS="-DMOIRA_EMULATE_ICACHE=false -DMOIRA_EMULATE_DCACHE=false -DMOIRA_ENABLE_DASM=false"
JITDEFS="-DM68K_JIT=1 -DSLJIT_HAVE_CONFIG_PRE=1"
CXXFLAGS="-arch $ARCH -std=c++20 -O2 -fvisibility=hidden -fvisibility-inlines-hidden -Wno-unused-parameter $DEFS $JITDEFS -I$MOIRA -I$ENGINE -I$SLJIT -I$CARBON"

# only the symbols of emu_m68k.map are exported, underscore-prefixed as Mach-O wants (operator new stays private)
awk '/global:/ { on = 1; next } /local:/ { on = 0 } on && /;/ { gsub(/[ \t;]/, ""); print "_" $0 }' "$ENGINE/emu_m68k.map" >"$BUILD/exports.txt"
[ -s "$BUILD/exports.txt" ] || { echo "engine_run: no exports in emu_m68k.map" >&2; exit 2; }

# newer SRC OBJ: SRC or anything it can include, as far as it is in these directories, changed after OBJ
stale() {
	[ ! -f "$1" ] || [ -n "$(find "$MOIRA" -newer "$1" -type f \( -name '*.h' -o -name '*.cpp' \) -print -quit)" ] \
		|| [ -n "$(find "$ENGINE" "$CARBON" -maxdepth 1 -newer "$1" -type f \( -name '*.h' -o -name '*.cpp' \) -print -quit)" ]
}

# build_objs OBJ_DIR SRC_DIR FILES...: compile what is missing or older than a source or than the flags
build_objs() {
	local odir="$1" sdir="$2" f o pid pids=()
	shift 2
	mkdir -p "$odir"
	if [ "$(cat "$odir/flags" 2>/dev/null)" != "$CXXFLAGS" ]; then rm -f "$odir"/*.o; echo "$CXXFLAGS" >"$odir/flags"; fi
	for f in "$@"; do
		o="$odir/$(echo "$f" | tr / _).o"
		if stale "$o"; then
			clang++ $CXXFLAGS -c "$sdir/$f" -o "$o" &
			pids+=($!)
		fi
	done
	for pid in ${pids[@]+"${pids[@]}"}; do wait "$pid"; done
}

# link_all OUT_DIR OBJ...: the dylib, and the tests next to it (they find the dylib through @loader_path)
link_all() {
	local out="$1"
	shift
	mkdir -p "$out"
	clang++ -arch $ARCH -dynamiclib -install_name @rpath/libdarling-m68k.dylib -Wl,-exported_symbols_list,"$BUILD/exports.txt" \
		"$@" -o "$out/libdarling-m68k.dylib"
	clang -arch $ARCH -std=gnu11 -O2 -Wall -Wextra -pthread -DM68K_TEST_WINDOW $JITDEFS -I"$ENGINE" "$TEST" \
		-L"$out" -ldarling-m68k -Wl,-rpath,@loader_path -o "$out/m68k_engine_window"
	clang -arch $ARCH -std=gnu11 -O2 -Wall -Wextra -pthread $JITDEFS -I"$ENGINE" "$SIGNALS" \
		-L"$out" -ldarling-m68k -Wl,-rpath,@loader_path -o "$out/m68k_engine_signals"
}

MOIRA_OBJS=()
for f in $MOIRA_SRCS; do MOIRA_OBJS+=("$BUILD/moira/$(echo "$f" | tr / _).o"); done
ENGINE_OBJS=("$BUILD/sljit/sljitLir.o")
for f in $ENGINE_SRCS; do ENGINE_OBJS+=("$BUILD/engine/$f.o"); done
build_objs "$BUILD/moira" "$MOIRA" $MOIRA_SRCS
build_objs "$BUILD/engine" "$ENGINE" $ENGINE_SRCS
# SLJIT's code generator is C, with hidden symbols (CMakeLists.txt)
mkdir -p "$BUILD/sljit"
clang -arch $ARCH -std=gnu11 -O2 -fvisibility=hidden $JITDEFS -I"$ENGINE" -I"$SLJIT" -c "$SLJIT/sljitLir.c" -o "$BUILD/sljit/sljitLir.o"
link_all "$BUILD/bin" "${MOIRA_OBJS[@]}" "${ENGINE_OBJS[@]}"
lipo -archs "$BUILD/bin/libdarling-m68k.dylib" | grep -qx "$ARCH" || { echo "FAIL the engine is not a $ARCH dylib" >&2; exit 1; }
# the engine's operator new and delete must not leave the dylib
if nm -gU "$BUILD/bin/libdarling-m68k.dylib" | grep -q '__Znwm\|__Znam\|__Zdl\|__Zda'; then echo "FAIL the dylib exports operator new" >&2; exit 1; fi
nm -gU "$BUILD/bin/libdarling-m68k.dylib" | grep -q ' _m68k_create_window$' || { echo "FAIL m68k_create_window is not exported" >&2; exit 1; }

FAILS=0

# with_limit SECONDS COMMAND...: kills COMMAND after SECONDS and returns 124. The clock is the parent's: the tests set
# ITIMER_REAL themselves, which would replace an alarm of their own process, and a broken engine can loop in a fault for ever.
with_limit() {
	perl -e 'my $s = shift; my $p = fork; defined $p or exit 126; if (!$p) { exec @ARGV; exit 127 }
		my $late = 0; $SIG{ALRM} = sub { $late = 1; kill "KILL", $p }; alarm $s; 1 while waitpid($p, 0) != $p;
		exit($late ? 124 : $? & 127 ? 128 + ($? & 127) : $? >> 8)' "$@"
}
# how_ended RC: the words for an exit status of with_limit
how_ended() { if [ "$1" -eq 124 ]; then echo "ended by the time limit"; else echo "rc=$1"; fi; }

echo "== the time limit ends a program that replaces ITIMER_REAL and loops"
printf '%s\n' '#include <sys/time.h>' 'int main(void) { struct itimerval off = { { 0, 0 }, { 0, 0 } }; setitimer(ITIMER_REAL, &off, 0); for (volatile int i = 0;; i++); }' \
	| clang -arch $ARCH -x c - -o "$BUILD/loops"
RC=0; with_limit 2 arch "-$ARCH" "$BUILD/loops" || RC=$?
[ "$RC" -eq 124 ] && echo "PASS the loop was ended by the time limit" || { echo "FAIL the loop: rc=$RC"; exit 1; }

# run_test DIR [TEST]: runs the test (default the window one) in DIR with a time limit, sets OUT and RC
run_test() {
	set +e
	OUT="$(cd "$BUILD" && with_limit "$RUN_TIMEOUT" arch "-$ARCH" "$1/${2:-m68k_engine_window}" 2>&1)"
	RC=$?
	set -e
}

echo "== engine test in window mode on the real engine"
run_test "$BUILD/bin"
printf '%s\n' "$OUT" | grep -E '^(FAIL|SKIP)' || true
NFAIL="$(printf '%s\n' "$OUT" | grep -c '^FAIL' || true)"
# a named skip is a platform's, listed above; a plain SKIP (the test's exit status 77) is a check that did not run
if [ "$RC" -eq 0 ] && [ "$NFAIL" -eq 0 ]; then
	echo "PASS m68k_engine (window): exit 0, $NFAIL FAIL lines"
else
	echo "FAIL m68k_engine (window): $(how_ended "$RC"), $NFAIL FAIL lines"
	printf '%s\n' "$OUT" | tail -5
	FAILS=$((FAILS + 1))
fi

# Rosetta 2 cannot take the test's storm of SIGSEGVs sent across threads: it stops with "rosetta error: unexpectedly got a
# signal in sigtramp" or hands the handler a fault it never raised, so the test is for native arm64 only. An Intel Mac's
# own behaviour is not known from here.
if [ "$ARCH" = "$HOST_ARCH" ]; then
	SIGNALS_OK=1
	echo "== signals test: a SIGSEGV sent to a thread that runs the engine, with a stale fault address"
	run_test "$BUILD/bin" m68k_engine_signals
	printf '%s\n' "$OUT" | tail -3
	if [ "$RC" -eq 0 ]; then echo "PASS m68k_engine_signals"; else echo "FAIL m68k_engine_signals: $(how_ended "$RC")"; FAILS=$((FAILS + 1)); fi
else
	SIGNALS_OK=0
	echo "SKIP(named): m68k_engine_signals and its probe run natively only, not as $ARCH under Rosetta 2 (see the comment above)"
fi
[ "$FAILS" -eq 0 ] || { echo "engine_run: the tests failed, no probes"; exit 1; }

# mutate NAME FILE SED_EXPR [TEST]: edits a scratch copy of an engine file (never the real one), builds the engine with it and
# runs the test (default the window one), which must then fail
mutate() {
	local name="$1" file="$2" expr="$3" test="${4:-m68k_engine_window}" mb="$BUILD/mut-$1" objs=() o f
	rm -rf "$mb"
	mkdir -p "$mb"
	cp "$ENGINE/$file" "$mb/$file"
	sed -i.orig "$expr" "$mb/$file"
	if cmp -s "$mb/$file" "$mb/$file.orig"; then echo "FAIL mutation $name did not apply"; exit 1; fi
	objs+=("$BUILD/sljit/sljitLir.o")
	for f in $ENGINE_SRCS; do
		if [ "$f" = "$file" ]; then
			clang++ $CXXFLAGS -c "$mb/$file" -o "$mb/$f.o"
			objs+=("$mb/$f.o")
		else
			objs+=("$BUILD/engine/$f.o")
		fi
	done
	link_all "$mb/bin" "${MOIRA_OBJS[@]}" "${objs[@]}"
	echo "== mutation $name (the test must fail)"
	run_test "$mb/bin" "$test"
	printf '%s\n' "$OUT" | grep '^FAIL' | cut -c1-110 | head -3 | sed 's/^/   caught: /' || true
	if [ "$RC" -ne 0 ]; then
		if [ "$RC" -eq 124 ]; then echo "PASS mutation $name was ended by the time limit, no check named it"; else echo "PASS mutation $name was caught (rc=$RC)"; fi
	else
		echo "FAIL mutation $name survived"
		FAILS=$((FAILS + 1))
	fi
	rm -rf "$mb"
}
mutate host-ignores-base emu_m68k.cpp \
	's/reinterpret_cast<uint8_t\*>(m_base + a)/reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(a))/'
mutate lowmem-without-base emu_m68k.cpp \
	's/m_lowmem(reinterpret_cast<uint8_t\*>(base + lowmem))/m_lowmem(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(lowmem)))/'
mutate fault-address-keeps-base emu_m68k.cpp \
	's/guard->address = address - guard->base;/guard->address = address;/'
mutate fault-range-not-offset emu_m68k.cpp \
	's/address >= guard->base + M68K_LOWMEM_SIZE \&\& address < guard->base + kFourGiB/address >= M68K_LOWMEM_SIZE \&\& address < kFourGiB/'
mutate trace-traps-without-base emu_m68k_trace.cpp \
	's/reinterpret_cast<const uint8_t\*>(base + entries_addr)/reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(entries_addr))/'
mutate current-guard-null emu_m68k.cpp \
	's/return g_guard_key_ok ? static_cast<Guard\*>(pthread_getspecific(g_guard_key)) : nullptr;/return nullptr;/'
mutate restore-guard-missing emu_m68k.cpp 's/SetCurrentGuard(guard.outer);//'
mutate bus-flag-reenabled emu_m68k.cpp \
	's/m_event = M68K_EVENT(M68K_EVENT_FAULT, m_access);/m_event = M68K_EVENT(M68K_EVENT_FAULT, m_access | (guard.signal == SIGBUS ? M68K_FAULT_BUS : 0));/'
mutate guard-base-zero emu_m68k.cpp 's/guard.base = m_base;/guard.base = 0;/'
mutate run-reject-removed emu_m68k.cpp 's/if (static_cast<uint64_t>(regs_addr) + sizeof(struct m68k_regs) > kFourGiB)/if (false)/'
mutate run-reject-off-by-one emu_m68k.cpp 's/sizeof(struct m68k_regs) > kFourGiB)/sizeof(struct m68k_regs) >= kFourGiB)/'
mutate fault-lower-bound-dropped emu_m68k.cpp 's/address >= guard->base + M68K_LOWMEM_SIZE \&\&/address >= guard->base \&\&/'
mutate fault-upper-bound-dropped emu_m68k.cpp 's/ \&\& address < guard->base + kFourGiB//'
if [ "$SIGNALS_OK" -eq 1 ]; then
	mutate darwin-sigbus-only-removed emu_m68k.cpp 's/const bool ours = sig == SIGBUS;/const bool ours = true;/' m68k_engine_signals
fi
# CLOCK_UPTIME_RAW and CLOCK_MONOTONIC differ by the time the machine slept: the probe can only tell them apart if it did
SLEPT=""
if printf '#include <time.h>\n#include <stdio.h>\nint main(void){printf("%%d\\n",(int)((clock_gettime_nsec_np(CLOCK_MONOTONIC)-clock_gettime_nsec_np(CLOCK_UPTIME_RAW))/1000000000ull));}' \
	| clang -arch $ARCH -x c - -o "$BUILD/slept" && SLEPT="$(run_arch "$BUILD/slept")"; then :; else
	echo "FAIL the helper that measures the machine's sleep did not build or run"
	FAILS=$((FAILS + 1))
fi
if [ -z "$SLEPT" ]; then
	:
elif [ "$SLEPT" -ge 2 ]; then
	mutate ticks-clock-monotonic emu_m68k.cpp 's/constexpr clockid_t kTicksClock = CLOCK_UPTIME_RAW;/constexpr clockid_t kTicksClock = CLOCK_MONOTONIC;/'
elif [ "${M68K_REQUIRE_SLEEP:-0}" = 1 ]; then
	echo "FAIL ticks-clock-monotonic probe: the machine has not slept ($SLEPT s between the clocks), it cannot tell them apart"
	FAILS=$((FAILS + 1))
else
	echo "SKIP(named): ticks-clock-monotonic probe needs a machine that has slept since boot"
fi
# the mutant that lets a window have the JIT. Where the host gives the JIT executable memory (an Intel Mac, Rosetta 2, Linux) the test sees
# the JIT object; where it does not (arm64 macOS) it sees the engine's line "no executable memory", which a window that is refused the JIT
# before it asks never prints
mutate window-has-jit emu_m68k.cpp 's/if (m_base)$/if (false)/'
mutate window-alignment-unchecked emu_m68k.cpp 's/base \& (page - 1) || //'
mutate window-wrap-unchecked emu_m68k.cpp 's/base > UINT64_MAX - size || //'
mutate window-guard-page-unchecked emu_m68k.cpp 's/size < kFourGiB + page || //'
mutate trace-lowmem-map-without-base emu_m68k_trace.cpp \
	's/reinterpret_cast<const uint8_t\*>(base + bitmap_addr)/reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(bitmap_addr))/'
mutate trace-name-without-base emu_m68k_trace.cpp \
	's/reinterpret_cast<const char\*>(base + name_addr)/reinterpret_cast<const char*>(static_cast<uintptr_t>(name_addr))/'

[ "$FAILS" -eq 0 ] && echo "engine_run: all checks passed" || { echo "engine_run: $FAILS check(s) failed"; exit 1; }

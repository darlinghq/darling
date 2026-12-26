#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds Moira (submodule src/external/moira) and the harness, runs the guests, then mutation probes
# that must each fail the suite. Env: M68K_BUILD (default ./build).
set -euo pipefail
export LC_ALL=C
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$HERE/../../../macos/host/host_arch.sh"
ROOT="$(cd "$HERE/../../../../../.." && pwd)"
MOIRA="${M68K_MOIRA:-$ROOT/src/external/moira/Moira}"
BUILD="${M68K_BUILD:-$HERE/build}"
RUN_TIMEOUT=20
[ -f "$MOIRA/Moira.h" ] || { echo "run: git submodule update --init src/external/moira" >&2; exit 2; }
mkdir -p "$BUILD"
BUILD="$(cd "$BUILD" && pwd)"

# Moira's core files, as in its CMakeLists.txt. Address errors on; caches off (guest memory changes under the CPU).
SRCS="Moira.cpp MoiraCore68000.cpp MoiraCore68010.cpp MoiraCore68020.cpp MoiraDebugger.cpp Cache/Cache.cpp \
FPU/MFloat80.cpp FPU/FpuEnv.cpp FPU/FpuEnvMath.cpp FPU/FpuFormats.cpp FPU/FPU.cpp MMU/MMU030.cpp MMU/MMU040.cpp"
DEFS="-DMOIRA_EMULATE_ADDRESS_ERROR=true -DMOIRA_EMULATE_ICACHE=false -DMOIRA_EMULATE_DCACHE=false"

# build_engine MOIRA_DIR OBJ_DIR: compile what is missing or older than a source or than DEFS
build_engine() {
    local mdir="$1" odir="$2" f o pid pids=()
    mkdir -p "$odir"
    if [ "$(cat "$odir/defs" 2>/dev/null)" != "$DEFS" ]; then rm -f "$odir"/*.o; echo "$DEFS" >"$odir/defs"; fi
    for f in $SRCS; do
        o="$odir/$(echo "$f" | tr / _).o"
        if [ ! -f "$o" ] || [ -n "$(find "$mdir" -newer "$o" -print -quit)" ]; then
            clang++ -arch "$HOST_ARCH" -std=c++20 -O2 $DEFS -I"$mdir" -c "$mdir/$f" -o "$o" &
            pids+=($!)
        fi
    done
    for pid in ${pids[@]+"${pids[@]}"}; do wait "$pid"; done
}

# build_host MOIRA_DIR OBJ_DIR HOST_CPP OUT
build_host() {
    clang++ -arch "$HOST_ARCH" -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter $DEFS -I"$1" -I"$ROOT/src/startup/mldr/macos" -c "$3" -o "$2/host.o"
    clang++ -arch "$HOST_ARCH" "$2"/*.o -o "$4"
}

FAILS=0
ok() { echo "PASS $1"; }
bad() { echo "FAIL $1"; FAILS=$((FAILS + 1)); }

# run_guest NAME sets OUT (stdout), ERR (stderr), RC; a hung guest is killed after RUN_TIMEOUT s (RC 142)
run_guest() {
    set +e
    perl -e 'alarm shift; exec @ARGV' "$RUN_TIMEOUT" "$BIN" --regs "$GUESTS/$1.bin" >"$BUILD/out.txt" 2>"$BUILD/err.txt"
    RC=$?
    set -e
    OUT="$(tr -d '\0' <"$BUILD/out.txt")"
    ERR="$(tr -d '\0' <"$BUILD/err.txt")"
}

expect_fault() { # NAME PATTERN
    run_guest "$1"
    if [ "$RC" -eq 70 ] && grep -q -- "$2" <<<"$ERR" && [ -z "$OUT" ]; then ok "$1 faults: $2"; else bad "$1 (rc=$RC, wanted fault '$2'): $ERR"; fi
}

expect_regs() { # NAME REGS-LINE
    run_guest "$1"
    if [ "$RC" -eq 0 ] && grep -qxF -- "$2" <<<"$ERR"; then ok "$1 registers"; else bad "$1 (rc=$RC): $ERR"; fi
}

suite() { # BIN
    BIN="$1"
    GUESTS="$BUILD/guests"
    python3 -I "$HERE/gen_guests.py" "$GUESTS"

    local lst name want got
    for lst in "$GUESTS"/*.lst; do
        name="$(basename "$lst" .lst)"
        want="$(tr 'A-Z' 'a-z' <"$lst" | tr -d ' ')"
        got="$("$BIN" --dis "$(wc -l <"$lst")" "$GUESTS/$name.bin" 2>/dev/null | tr 'A-Z' 'a-z' | tr -d ' ')"
        if [ -n "$want" ] && [ "$want" = "$got" ]; then ok "$name encodings match Moira's disassembly"; else bad "$name disassembly differs"; fi
    done

    run_guest hello
    if [ "$RC" -eq 0 ] && [ "$OUT" = "hello m68k" ]; then ok "hello prints 'hello m68k', exit 0"; else bad "hello (rc=$RC out='$OUT')"; fi
    WANT_T=0; [ -z "${M68K_ROSETTA:-}" ] || WANT_T=1 # a Rosetta smoke sets M68K_ROSETTA=1 and expects translated=1
    grep -q "host $HOST_ARCH, sysctl.proc_translated=$WANT_T\$" <<<"$ERR" && ok "harness reports the $HOST_ARCH host, proc_translated=$WANT_T" || bad "harness reports the wrong host: $ERR"
    run_guest alias
    if [ "$RC" -eq 0 ] && [ "$OUT" = "alias" ]; then ok "alias: address 0x10001012 reaches 0x001012 (24-bit mask)"; else bad "alias (rc=$RC out='$OUT')"; fi
    run_guest maskrw
    if [ "$RC" -eq 0 ]; then ok "maskrw: byte read and write through 0x10000000-aliased addresses (Moira masks to 24 bits)"; else bad "maskrw (rc=$RC): $ERR"; fi
    run_guest exit7
    if [ "$RC" -eq 7 ]; then ok "exit7 status 7"; else bad "exit7 (rc=$RC)"; fi

    expect_regs arith "regs: d0=00000002 d1=00000054 d2=00000007 d3=00000010 d4=00000037 d5=00000000 d6=deadbeef d7=00001234 a0=00000000 a1=00000000 a2=deadbeef a3=0000002a a4=00000000 a5=00000000 a6=00000000 a7=00100000"
    expect_regs flags "regs: d0=00000002 d1=ffffffff d2=000000ff d3=00000000 d4=000000ff d5=000000ff d6=00000001 d7=000000ff a0=00000000 a1=00000000 a2=00000000 a3=00000000 a4=00000000 a5=00000000 a6=00000000 a7=00100000"

    expect_fault addrerr 'vector 3 (address error)'
    expect_fault oob_read 'read of 1 byte(s) outside guest RAM at 0x100000'
    expect_fault oob_write 'write of 1 byte(s) outside guest RAM at 0x100000'
    expect_fault oob_straddle 'read of 2 byte(s) outside guest RAM at 0x100000'
    expect_fault badwrite 'write: buffer outside guest RAM'
    expect_fault neglen 'write: buffer outside guest RAM'
    expect_fault badtrap 'vector 33'
    expect_fault badcall 'unknown harness call 9'
    expect_fault hang 'instruction budget exhausted (pc=00100'
}

build_engine "$MOIRA" "$BUILD/obj"
build_host "$MOIRA" "$BUILD/obj" "$HERE/m68k_host.cpp" "$BUILD/m68k_host"
file "$BUILD/m68k_host" | grep -q "$HOST_ARCH" || { echo "FAIL harness is not a $HOST_ARCH binary" >&2; exit 1; }
echo "== suite on the real engine and harness"
suite "$BUILD/m68k_host"
[ "$FAILS" -eq 0 ] || { echo "run: $FAILS check(s) failed"; exit 1; }

# mutate NAME harness|moira SED_EXPR: edit a scratch copy (host.cpp, or Moira's MoiraALU_cpp.h); the suite must then fail
mutate() {
    local name="$1" kind="$2" expr="$3" mdir="$MOIRA" mb="$BUILD/mut-$1" target before
    rm -rf "$mb"
    mkdir -p "$mb/obj"
    cp "$HERE/m68k_host.cpp" "$mb/host.cpp"
    if [ "$kind" = harness ]; then
        target="$mb/host.cpp"
        cp "$BUILD"/obj/*.o "$BUILD/obj/defs" "$mb/obj/"
    else
        cp -R "$MOIRA" "$mb/moira"
        mdir="$mb/moira"
        target="$mdir/MoiraALU_cpp.h"
    fi
    cp "$target" "$target.orig"
    sed -i.bak "$expr" "$target"
    if cmp -s "$target" "$target.orig"; then echo "FAIL mutation $name did not apply"; exit 1; fi
    [ "$kind" = harness ] || build_engine "$mdir" "$mb/obj"
    build_host "$mdir" "$mb/obj" "$mb/host.cpp" "$mb/m68k_host"
    before=$FAILS
    echo "== mutation $name (suite must fail)"
    suite "$mb/m68k_host" >"$mb/log"
    grep '^FAIL' "$mb/log" | cut -c1-100 | sed 's/^/   caught: /' || true
    if [ "$FAILS" -gt "$before" ]; then echo "PASS mutation $name was caught"; FAILS=$before; else echo "FAIL mutation $name survived"; FAILS=$((FAILS + 1)); fi
    rm -rf "$mb"
}
mutate moira-mulu moira 's/u32 result = op1 \* op2;/u32 result = op1 * op2 + 1;/'
mutate moira-add-overflow moira '620,630s/reg.sr.v = NBIT<S>(.*);/reg.sr.v = 0;/'
mutate bounds-ignore-length harness 's/addr <= kRamSize - n; }/addr < kRamSize; }/'
mutate bounds-no-size-check harness 's/return n <= kRamSize \&\& addr/return addr/'
mutate write-buffer-unchecked harness 's/if (!in_ram(at, len))/if (false)/'
mutate budget-unbounded harness 's/n < kBudget/true/'

[ "$FAILS" -eq 0 ] && echo "run: all checks passed" || { echo "run: $FAILS check(s) failed"; exit 1; }

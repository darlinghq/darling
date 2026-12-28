#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds and runs private arm64 libdispatch.dylib (Release -O2, zero .sdk/ leaks)
# under dyld + launch with a -O2 C/Blocks guest, host tick drift check, and 7 mutation probes.
set -euo pipefail
exec 3>&2 # the kill check reports here: mutation runs redirect stderr

HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
MLDR="$REPO/src/startup/mldr/macos"
LS_DIR="$MLDR/libsystem"
LD_CFG="$MLDR/libdispatch"
DYLD_DIR="$MLDR/dyld-port"
OUT="${OUT:-$REPO/build-macos/libdispatch-rt}"
EXT="${EXT:-$REPO/build-macos/userland-probe/ext}"
CXX_EXT="${CXX_EXT:-$REPO/build-macos/dyld/ext}"
MUSL="${MUSL:-$REPO/build-macos/musl}"
PREBUILT_DYLD_DIR="${PREBUILT_DYLD_DIR:-$REPO/build-macos/dyld/out}"
SDK="$(xcrun --sdk macosx --show-sdk-path)"
SDK="${SDK%/}"
RES="$(cd "$(clang -print-resource-dir)/include" && pwd -P)"

. "$HERE/../../../src/startup/mldr/macos/host/host_arch.sh"
require_host_arch arm64 "arm64-native guests run in-process (co-residence path)"
. "$HERE/need_dyld.sh"
need_dyld "$PREBUILT_DYLD_DIR"
refuse_shared "$OUT"
[ -d "$EXT/libdispatch/src" ] || { echo "FAIL: missing darling-libdispatch in $EXT" >&2; exit 2; }
[ -d "$CXX_EXT/libcxx/include" ] && [ -d "$CXX_EXT/libcxxabi/include" ] || { echo "FAIL: missing CXX_EXT in $CXX_EXT" >&2; exit 2; }

mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd -P)"
EXT="$(cd "$EXT" && pwd -P)"
CXX_EXT="$(cd "$CXX_EXT" && pwd -P)"
LS_OUT="$OUT/ls"
LD_OUT="$OUT/libdispatch"
TM="$OUT/rt"
R="$TM/root"
MUT_BASE="$OUT/mut"

cleanup() {
	if [ -n "${OUT:-}" ] && [ -d "$MUT_BASE" ]; then
		rm -rf "$MUT_BASE"
	fi
}
trap cleanup EXIT

bound() { perl -e 'alarm 30; exec @ARGV' -- "$@"; }

mkdir -p "$LS_OUT/tbd" "$LD_OUT" "$TM" "$R/usr/lib" "$R/app" "$MUT_BASE"

echo "== build private libSystem.B.dylib & libdispatch.dylib"
MUSL="$MUSL" "$LS_DIR/build.sh" "$LS_DIR" "$LS_OUT" > "$OUT/ls.build" 2>&1 || { cat "$OUT/ls.build" >&2; exit 2; }
cp "$LS_DIR/libSystem.tbd" "$LS_OUT/tbd/libSystem.tbd"
EXT="$EXT" CXX_EXT="$CXX_EXT" LS_OUT="$LS_OUT" OUT="$LD_OUT" "$LD_CFG/build.sh"

echo "== verify link facts & zero hidden Mach fallbacks exported"
ls_syms="$(python3 -I "$LS_DIR/tbd_symbols.py" "$LS_DIR/libSystem.tbd" | LC_ALL=C sort -u)"
ls_cnt="$(printf '%s\n' "$ls_syms" | wc -l | tr -d ' ')"
ld_imports="$(nm -u "$LD_OUT/libdispatch.dylib" | awk 'NF{print $NF}' | LC_ALL=C sort -u)"
ld_missing="$(LC_ALL=C comm -23 <(printf '%s\n' "$ld_imports") <(printf '%s\n' "$ls_syms"))"
[ -z "$ld_missing" ] || { echo "FAIL: unresolved imports vs libSystem.B.dylib ($ls_cnt):" >&2; printf '%s\n' "$ld_missing" >&2; exit 3; }
for hsym in _host_get_special_port _host_request_notification _mach_port_request_notification _mach_msg_destroy _mach_make_memory_entry_64 _mach_vm_allocate _mach_vm_deallocate _thread_get_special_reply_port _thread_destruct_special_reply_port __dispatch_mach_special_reply_key ___udivti3; do
	if nm -gU "$LD_OUT/libdispatch.dylib" | awk '{print $3}' | grep -qxF "$hsym"; then
		echo "FAIL: hidden Mach fallback leaked into exports: $hsym" >&2
		exit 3
	fi
done
echo "  ok: nm -u resolved 100% against libSystem.B.dylib ($ls_cnt exports), 0 hidden fallbacks leaked"

echo "== prepare dyld + launch"
LCF=(-arch "$HOST_ARCH" -O2 -Wall -Wextra -Werror -fno-stack-protector -ffreestanding -fno-builtin -I"$MLDR" -I"$REPO/src/startup/mldr")
clang "${LCF[@]}" -c "$MLDR/macho_map.c" -o "$TM/macho_map.o"
clang "${LCF[@]}" -c "$MLDR/gmem.c" -o "$TM/gmem.o"
clang "${LCF[@]}" -c "$DYLD_DIR/launch.c" -o "$TM/launch.o"
clang -arch "$HOST_ARCH" -nostdlib -Wl,-e,_start -L"$SDK/usr/lib" -lSystem "$TM/macho_map.o" "$TM/gmem.o" "$TM/launch.o" -o "$TM/launch"
codesign -s - -f "$TM/launch" 2> /dev/null
copy_dyld "$TM/dyld"
codesign -s - -f "$TM/dyld" 2> /dev/null

echo "== build -O2 C/Blocks guest (zero .sdk/ leaks)"
clang -arch arm64 -mmacosx-version-min=11.0 -O2 -fblocks -Wall -Wextra -Werror \
	-nostdinc -DOS_OBJECT_USE_OBJC=0 -D__BLOCKS__ -DPRIVATE=0 \
	-I "$LD_CFG" -I "$EXT/libdispatch" -isystem "$LS_DIR/libc/include" -isystem "$RES" \
	-MD -MF "$TM/guest.d" -c "$HERE/libdispatch_guest.c" -o "$TM/guest.o"
python3 -I - "$TM/guest.d" "$SDK" "$HERE" "$LD_CFG" "$EXT/libdispatch" "$LS_DIR/libc/include" "$RES" "$TM" <<'PY'
import os, sys
df, sdk = sys.argv[1], os.path.realpath(sys.argv[2]) if sys.argv[2] else ""
allowed = tuple(os.path.realpath(p).rstrip("/") + "/" for p in sys.argv[3:])
text = open(df, "r", encoding="utf-8").read().replace("\\\n", " ")
leaks = []
for tok in text.split():
    if tok.endswith(":"):
        continue
    real = os.path.realpath(os.path.join(os.getcwd(), tok))
    if ".sdk/" in real or (sdk and real.startswith(sdk.rstrip("/") + "/")):
        leaks.append((tok, real))
    elif not real.startswith(allowed):
        leaks.append((tok, real))
if leaks:
    sys.exit(f"FAIL: guest -MD header leak: {leaks[:10]}")
PY
clang -arch arm64 -mmacosx-version-min=11.0 -nostdlib -Wl,-e,_main \
	-Wl,-no_fixup_chains -L"$LS_OUT/tbd" -lSystem -L"$LD_OUT" -ldispatch \
	"$TM/guest.o" -o "$R/app/libdispatch_guest"
codesign -s - -f "$R/app/libdispatch_guest" 2> /dev/null
R="$(cd "$R" && pwd -P)"

cat > "$TM/host_time.c" <<'EOF'
#include <mach/mach_time.h>
#include <stdio.h>
int main(void) {
	mach_timebase_info_data_t tb = { 0, 0 };
	if (mach_timebase_info(&tb) != 0 || tb.denom == 0) return 1;
	printf("%llu %llu %u %u\n",
		(unsigned long long)mach_absolute_time(),
		(unsigned long long)mach_continuous_time(),
		tb.numer, tb.denom);
	return 0;
}
EOF
clang -arch "$HOST_ARCH" -O2 "$TM/host_time.c" -o "$TM/host_time"
codesign -s - -f "$TM/host_time" 2> /dev/null

run_guest() {
	local dylib="$1" tag="$2" ls_dylib="${3:-$LS_OUT/libSystem.B.dylib}"
	rc=0
	rm -f "$R/usr/lib/libSystem.B.dylib"; cp "$ls_dylib" "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
	rm -f "$R/usr/lib/libdispatch.dylib"; cp "$dylib" "$R/usr/lib/libdispatch.dylib"
	bound env -i "$TM/launch" --root "$R" "$TM/dyld" "$R/app/libdispatch_guest" > "$TM/$tag.out" 2> "$TM/$tag.err" || rc=$?
	[ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict" >&3; exit 6; }
}

echo "== -O2 guest run (under dyld + launch)"
host_before="$("$TM/host_time")"
run_guest "$LD_OUT/libdispatch.dylib" baseline
host_after="$("$TM/host_time")"
cat "$TM/baseline.out"
if [ "$rc" -ne 0 ]; then
	echo "FAIL: baseline guest exited rc=$rc" >&2
	cat "$TM/baseline.err" >&2
	exit 4
fi
for line in once_ok=1 sync_ok=1 serial_async_ok=1 group_conc_ok=1 sem_ok=1 data_ok=1 "timer_ok=1 ticks=3 twait=0" "wtimer_ok=1 wticks=2 wtwait=0" "mach_ok=1 conn=1" "srp_ok=1 r0=0/15/15 r1=0/17/0 r2=0/17/0 r3=4/0 rnull=15" ALL_OK=1; do
	grep -q "$line" "$TM/baseline.out" || { echo "FAIL: missing '$line' in baseline output" >&2; exit 4; }
done
time_stats="$(python3 -I - "$TM/baseline.out" "$host_before" "$host_after" <<'PY'
import re, sys
text = open(sys.argv[1], "r", encoding="utf-8").read()
m = re.search(r"mach_times abs=(\d+) cont=(\d+)", text)
if not m:
    sys.exit("FAIL: missing mach_times line in baseline output")
g_abs, g_cont = int(m.group(1)), int(m.group(2))
hb_abs, hb_cont, numer, denom = map(int, sys.argv[2].split())
ha_abs, ha_cont, _, _ = map(int, sys.argv[3].split())
def to_ms(ticks):
    return ticks * numer / denom / 1e6
if not (hb_abs <= g_abs <= ha_abs):
    sys.exit(f"FAIL: guest mach_absolute_time {g_abs} outside host bracket [{hb_abs}, {ha_abs}]")
if not (hb_cont <= g_cont <= ha_cont):
    sys.exit(f"FAIL: guest mach_continuous_time {g_cont} outside host bracket [{hb_cont}, {ha_cont}]")
h_sleep_b = hb_cont - hb_abs
h_sleep_a = ha_cont - ha_abs
g_sleep = g_cont - g_abs
sleep_err = g_sleep - h_sleep_b
max_ticks = 50 * 1000000 * denom // numer
if not (h_sleep_b - max_ticks <= g_sleep <= h_sleep_a + max_ticks):
    sys.exit(f"FAIL: guest (cont-abs) drift {sleep_err} ticks ({to_ms(sleep_err):.2f} ms) >= 50 ms vs host [{h_sleep_b}, {h_sleep_a}]")
min_sleep_ticks = 5 * 1000 * 1000000 * denom // numer
print(f"  ok: abs in [host_b+{g_abs - hb_abs}, host_a-{ha_abs - g_abs}] ticks, sleep_offset_err={sleep_err:+d} ticks ({to_ms(sleep_err):+.4f} ms), host_sleep={h_sleep_b} ticks ({to_ms(h_sleep_b)/1000:.2f} s)", file=sys.stderr)
print(h_sleep_b, min_sleep_ticks)
PY
)"
read -r sleep_delta min_sleep_ticks <<< "$time_stats"
echo "  ok: all 10 libdispatch runtime checks + host/guest mach time bracket passed"

echo "== mutation probes (7 total: 4 libdispatch + 3 libSystem)"
mutate_ld() {
	local name="$1" rel="$2" needle="$3" repl="$4" want="$5"
	local mdir="$MUT_BASE/$name"
	mkdir -p "$mdir/ext" "$mdir/out"
	copy_tree "$EXT/libdispatch" "$mdir/ext/libdispatch"
	python3 -I - "$mdir/ext/libdispatch/$rel" "$needle" "$repl" <<'PY'
import pathlib, sys
p = pathlib.Path(sys.argv[1])
needle, repl = sys.argv[2], sys.argv[3]
text = p.read_text(encoding="utf-8")
cnt = text.count(needle)
if cnt != 1:
    sys.exit(f"FAIL: mutation anchor matched {cnt} times (expected 1) in {p}")
p.write_text(text.replace(needle, repl, 1), encoding="utf-8")
PY
	EXT="$mdir/ext" CXX_EXT="$CXX_EXT" LS_OUT="$LS_OUT" OUT="$mdir/out" "$LD_CFG/build.sh" > "$mdir/build.log" 2>&1 || {
		echo "FAIL: mutation $name failed to build:" >&2; tail -20 "$mdir/build.log" >&2; exit 6;
	}
	run_guest "$mdir/out/libdispatch.dylib" "mut_$name"
	if [ "$rc" -ne 1 ] || grep -q 'ALL_OK=1' "$TM/mut_$name.out"; then
		echo "FAIL: mutation $name did not exit cleanly with rc=1 (rc=$rc)" >&2
		cat "$TM/mut_$name.out" >&2
		exit 6
	fi
	if ! grep -q "$want" "$TM/mut_$name.out"; then
		echo "FAIL: mutation $name failed without expected marker '$want' (rc=$rc)" >&2
		cat "$TM/mut_$name.out" >&2
		exit 6
	fi
	echo "  ok: mutation '$name' caught (rc=$rc, matched '$want')"
}

mutate_ld once_repeat src/once.c 'dispatch_once_f(val, block, _dispatch_Block_invoke(block));' '((void)val, block());' 'once_ok=0 count=5 fcount=1'
mutate_ld sem_signal_noop src/semaphore.c 'long value = os_atomic_inc2o(dsema, dsema_value, release);' 'long value = 1; (void)dsema;' 'sem_ok=0'
mutate_ld data_size_zero src/data.c 'return dd->size;' 'return 0;' 'data_ok=0'
mutate_ld mach_msg_size_zero src/mach.c 'dmsg->dmsg_size = size;' 'dmsg->dmsg_size = 0; (void)size;' 'mach_ok=0 conn=1'

# Regression probe: break thread_get_special_reply_port() to return MACH_PORT_NULL (must trap inside src/mach.c).
ls_srp_src="$MUT_BASE/ls_srp_src"
ls_srp_out="$MUT_BASE/ls_srp_out"
mkdir -p "$ls_srp_out"
cp -R "$LS_DIR" "$ls_srp_src"
python3 -I - "$ls_srp_src/libsystem_mach.c" <<'PY'
import pathlib, sys
p = pathlib.Path(sys.argv[1])
needle = "mach_port_t thread_get_special_reply_port(void) { return (mach_port_t)MACH_T1(MACH_N_THREAD_GET_SPECIAL_REPLY_PORT, 0); }"
repl = "mach_port_t thread_get_special_reply_port(void) { return 0; }"
text = p.read_text(encoding="utf-8")
cnt = text.count(needle)
if cnt != 1:
    sys.exit(f"FAIL: thread_get_special_reply_port anchor matched {cnt} times (expected 1) in {p}")
p.write_text(text.replace(needle, repl, 1), encoding="utf-8")
PY
MUSL="$MUSL" "$ls_srp_src/build.sh" "$ls_srp_src" "$ls_srp_out" > "$MUT_BASE/ls_srp.build" 2>&1 || {
	echo "FAIL: mutation srp_null failed to build:" >&2; tail -20 "$MUT_BASE/ls_srp.build" >&2; exit 6;
}
run_guest "$LD_OUT/libdispatch.dylib" mut_srp_null "$ls_srp_out/libSystem.B.dylib"
if [ "$rc" -ne 133 ] || grep -q 'ALL_OK=1' "$TM/mut_srp_null.out" || ! grep -q 'wtimer_ok=1 wticks=2 wtwait=0' "$TM/mut_srp_null.out"; then
	echo "FAIL: mutation srp_null did not trap as expected (rc=$rc)" >&2
	cat "$TM/mut_srp_null.out" >&2
	exit 6
fi
echo "  ok: mutation 'srp_null' caught (rc=$rc, wtimer_ok=1 wticks=2 wtwait=0)"

# Regression probe: break thread_destruct_special_reply_port(ALL) srdelta -1 -> 0 (must fail srp_ok).
ls_srpd_src="$MUT_BASE/ls_srpd_src"
ls_srpd_out="$MUT_BASE/ls_srpd_out"
mkdir -p "$ls_srpd_out"
cp -R "$LS_DIR" "$ls_srpd_src"
python3 -I - "$ls_srpd_src/libsystem_mach.c" <<'PY'
import pathlib, sys
p = pathlib.Path(sys.argv[1])
needle = """\tcase 0: /* THREAD_SPECIAL_REPLY_PORT_ALL */
\t\treturn mach_port_destruct(self, reply_port, -1, 0);"""
repl = """\tcase 0: /* THREAD_SPECIAL_REPLY_PORT_ALL */
\t\treturn mach_port_destruct(self, reply_port, 0, 0);"""
text = p.read_text(encoding="utf-8")
cnt = text.count(needle)
if cnt != 1:
    sys.exit(f"FAIL: thread_destruct_special_reply_port anchor matched {cnt} times (expected 1) in {p}")
p.write_text(text.replace(needle, repl, 1), encoding="utf-8")
PY
MUSL="$MUSL" "$ls_srpd_src/build.sh" "$ls_srpd_src" "$ls_srpd_out" > "$MUT_BASE/ls_srpd.build" 2>&1 || {
	echo "FAIL: mutation srp_destruct_bad failed to build:" >&2; tail -20 "$MUT_BASE/ls_srpd.build" >&2; exit 6;
}
run_guest "$LD_OUT/libdispatch.dylib" mut_srp_destruct_bad "$ls_srpd_out/libSystem.B.dylib"
if [ "$rc" -ne 1 ] || grep -q 'ALL_OK=1' "$TM/mut_srp_destruct_bad.out" || ! grep -q 'srp_ok=0' "$TM/mut_srp_destruct_bad.out"; then
	echo "FAIL: mutation srp_destruct_bad did not fail cleanly with srp_ok=0 (rc=$rc)" >&2
	cat "$TM/mut_srp_destruct_bad.out" >&2
	exit 6
fi
echo "  ok: mutation 'srp_destruct_bad' caught (rc=$rc, matched 'srp_ok=0')"

# Regression probe: revert mach_absolute_time() to raw cntvct_el0 (must break dispatch_time timer when host has sleep offset).
if [ "$sleep_delta" -gt "$min_sleep_ticks" ]; then
	ls_msrc="$MUT_BASE/ls_cntvct_src"
	ls_mout="$MUT_BASE/ls_cntvct_out"
	mkdir -p "$ls_mout"
	cp -R "$LS_DIR" "$ls_msrc"
	python3 -I - "$ls_msrc/libsystem_mach.c" <<'PY'
import pathlib, sys
p = pathlib.Path(sys.argv[1])
needle = "return (mach_u64)MACH_T1(MACH_N_ABSOLUTE_TIME, 0);"
repl = "return read_cntvct();"
text = p.read_text(encoding="utf-8")
cnt = text.count(needle)
if cnt != 1:
    sys.exit(f"FAIL: mach_abs_cntvct anchor matched {cnt} times (expected 1) in {p}")
p.write_text(text.replace(needle, repl, 1), encoding="utf-8")
PY
	MUSL="$MUSL" "$ls_msrc/build.sh" "$ls_msrc" "$ls_mout" > "$MUT_BASE/ls_cntvct.build" 2>&1 || {
		echo "FAIL: mutation mach_abs_cntvct failed to build:" >&2; tail -20 "$MUT_BASE/ls_cntvct.build" >&2; exit 6;
	}
	run_guest "$LD_OUT/libdispatch.dylib" mut_mach_abs_cntvct "$ls_mout/libSystem.B.dylib"
	if [ "$rc" -ne 1 ] || grep -q 'ALL_OK=1' "$TM/mut_mach_abs_cntvct.out"; then
		echo "FAIL: mutation mach_abs_cntvct did not exit cleanly with rc=1 (rc=$rc)" >&2
		cat "$TM/mut_mach_abs_cntvct.out" >&2
		exit 6
	fi
	if ! grep -q 'timer_ok=0 ticks=0 twait=49' "$TM/mut_mach_abs_cntvct.out"; then
		echo "FAIL: mutation mach_abs_cntvct failed without expected 'timer_ok=0 ticks=0 twait=49' (rc=$rc)" >&2
		cat "$TM/mut_mach_abs_cntvct.out" >&2
		exit 6
	fi
	if ! grep -q 'wtimer_ok=1 wticks=2 wtwait=0' "$TM/mut_mach_abs_cntvct.out"; then
		echo "FAIL: mutation mach_abs_cntvct failed without expected 'wtimer_ok=1 wticks=2 wtwait=0' (rc=$rc)" >&2
		cat "$TM/mut_mach_abs_cntvct.out" >&2
		exit 6
	fi
	echo "  ok: mutation 'mach_abs_cntvct' caught (rc=$rc, matched 'timer_ok=0 ticks=0 twait=49' and 'wtimer_ok=1 wticks=2 wtwait=0')"
else
	echo "  skip: mutation 'mach_abs_cntvct' (host sleep_delta=$sleep_delta <= $min_sleep_ticks ticks / 5s)"
fi

echo "libdispatch_run PASS"

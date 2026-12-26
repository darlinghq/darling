#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds and runs private arm64 libdispatch.dylib (Release -O2, zero .sdk/ leaks)
# under dyld + launch with a -O2 C/Blocks guest and 3 mutation probes.
set -euo pipefail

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

[ "$(uname -m)" = arm64 ] || { echo "FAIL: arm64 host expected" >&2; exit 2; }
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

bound() { perl -e 'alarm 20; exec @ARGV' -- "$@"; }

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
for hsym in _host_get_special_port _host_request_notification _mach_port_request_notification _mach_msg_destroy _mach_make_memory_entry_64 _mach_vm_allocate _mach_vm_deallocate ___udivti3; do
	if nm -gU "$LD_OUT/libdispatch.dylib" | awk '{print $3}' | grep -qxF "$hsym"; then
		echo "FAIL: hidden Mach fallback leaked into exports: $hsym" >&2
		exit 3
	fi
done
echo "  ok: nm -u resolved 100% against libSystem.B.dylib ($ls_cnt exports), 0 hidden fallbacks leaked"

echo "== prepare dyld + launch"
if [ ! -x "$PREBUILT_DYLD_DIR/dyld" ]; then
	OUT="$PREBUILT_DYLD_DIR" "$DYLD_DIR/build.sh" > "$TM/dyld.build" 2>&1 || { tail -20 "$TM/dyld.build" >&2; exit 2; }
fi
LCF=(-arch arm64 -O2 -Wall -Wextra -Werror -fno-stack-protector -ffreestanding -fno-builtin -I"$MLDR" -I"$REPO/src/startup/mldr")
clang "${LCF[@]}" -c "$MLDR/macho_map.c" -o "$TM/macho_map.o"
clang "${LCF[@]}" -c "$MLDR/gmem.c" -o "$TM/gmem.o"
clang "${LCF[@]}" -c "$DYLD_DIR/launch.c" -o "$TM/launch.o"
clang -arch arm64 -nostdlib -Wl,-e,_start -L"$SDK/usr/lib" -lSystem "$TM/macho_map.o" "$TM/gmem.o" "$TM/launch.o" -o "$TM/launch"
codesign -s - -f "$TM/launch" 2> /dev/null
cp "$PREBUILT_DYLD_DIR/dyld" "$TM/dyld"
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

cp "$LS_OUT/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib"
run_guest() {
	local dylib="$1" tag="$2"
	rc=0
	cp "$dylib" "$R/usr/lib/libdispatch.dylib"
	bound env -i "$TM/launch" --root "$R" "$TM/dyld" "$R/app/libdispatch_guest" > "$TM/$tag.out" 2> "$TM/$tag.err" || rc=$?
}

echo "== -O2 guest run (under dyld + launch)"
run_guest "$LD_OUT/libdispatch.dylib" baseline
cat "$TM/baseline.out"
if [ "$rc" -ne 0 ]; then
	echo "FAIL: baseline guest exited rc=$rc" >&2
	cat "$TM/baseline.err" >&2
	exit 4
fi
for line in once_ok=1 sync_ok=1 serial_async_ok=1 group_conc_ok=1 sem_ok=1 data_ok=1 timer_ok=1 ALL_OK=1; do
	grep -q "$line" "$TM/baseline.out" || { echo "FAIL: missing '$line' in baseline output" >&2; exit 4; }
done
echo "  ok: all 7 libdispatch runtime checks passed"

echo "== mutation probes (3 required)"
mutate_ld() {
	local name="$1" rel="$2" needle="$3" repl="$4" want="$5"
	local mdir="$MUT_BASE/$name"
	mkdir -p "$mdir/ext" "$mdir/out"
	cp -R "$EXT/libdispatch" "$mdir/ext/libdispatch"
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
	if [ "$rc" = 0 ] && grep -q 'ALL_OK=1' "$TM/mut_$name.out"; then
		echo "FAIL: mutation $name survived!" >&2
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

echo "libdispatch_run PASS"

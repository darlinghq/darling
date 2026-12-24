#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Compiles Apache-2.0 darling-libdispatch core C/C++ sources at -O2 against clean-room headers only (zero .sdk/ leaks),
# diffs undefined symbols against private libSystem.tbd + libc++abi.dylib + libc++.1.dylib, and runs a mutation probe.
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
EXT="$(cd "${EXT:-$REPO/build-macos/userland-probe/ext}" && pwd -P)"
CXX_OUT="$(cd "${CXX_OUT:-$REPO/build-macos/cxx/out}" && pwd -P)"
CXX_EXT="$(cd "${CXX_EXT:-$REPO/build-macos/dyld/ext}" && pwd -P)"
OUT="${OUT:-$REPO/build-macos/libdispatch-compile}"
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd -P)"
LD="$EXT/libdispatch"
LS="$REPO/src/startup/mldr/macos/libsystem"
LIBCXX_HERE="$REPO/src/startup/mldr/macos/libcxx"
RES="$(cd "$(clang -print-resource-dir)/include" && pwd -P)"
SDK="${SDK-$(xcrun --sdk macosx --show-sdk-path 2>/dev/null || true)}"
SDK="${SDK%/}"

[ -d "$LD/src" ] || { echo "FAIL: missing darling-libdispatch in $EXT"; exit 2; }
[ -f "$CXX_OUT/libc++abi.dylib" ] && [ -f "$CXX_OUT/libc++.1.dylib" ] || { echo "FAIL: missing C++ runtime dylibs in $CXX_OUT"; exit 2; }
[ -d "$CXX_EXT/libcxx/include" ] && [ -d "$CXX_EXT/libcxxabi/include" ] || { echo "FAIL: missing CXX_EXT headers in $CXX_EXT"; exit 2; }

SRCS=(
	src/allocator.c
	src/apply.c
	src/benchmark.c
	src/block.cpp
	src/data.c
	src/event/event.c
	src/event/event_kevent.c
	src/event/workqueue.c
	src/init.c
	src/io.c
	src/object.c
	src/once.c
	src/queue.c
	src/semaphore.c
	src/shims.c
	src/shims/lock.c
	src/shims/yield.c
	src/source.c
	src/time.c
	src/transform.c
)

compile_set() {
	local cfg_dir="$1" dest="$2"
	mkdir -p "$dest"
	rm -f "$dest"/*.o "$dest"/*.d "$dest"/*.err "$dest/sdk-leak.txt"
	local base_flags=(
		-arch arm64 -mmacosx-version-min=11.0 -O2 -fPIC -w
		-nostdinc -nostdinc++
		-Dtypeof=__typeof__ -DDARLING -DPRIVATE -D__PTHREAD_EXPOSE_INTERNALS__ -D__BLOCKS__
		-Wno-int-conversion
		-D__DARWIN_UNIX03 -DDISPATCH_USE_DTRACE=0 -DDISPATCH_USE_INTERNAL_WORKQUEUE=1
		-DDISPATCH_USE_KEVENT_WORKQUEUE=0 -DDISPATCH_USE_KEVENT_WORKLOOP=0
		-DHAVE_PTHREAD_WORKQUEUE_QOS=0 -DVOUCHER_USE_MACH_VOUCHER=0
		-DDISPATCH_USE_WORKQUEUE_NARROWING=0 -DOS_ATOMIC_CONFIG_MEMORY_ORDER_DEPENDENCY=1
		'-DDISPATCH_OBJC_CLASS_DECL(name)=extern void *__dispatch_objc_stub_##name'
		-I "$cfg_dir" -I "$LD" -I "$LD/private" -I "$LD/src"
	)
	local sysinc=(-isystem "$LS/libc/include" -isystem "$RES")
	local ok=0 fail=0 s safe extra=()
	for s in "${SRCS[@]}"; do
		safe="${s//\//__}"
		if [[ "$s" == *.cpp ]]; then
			extra=(-fno-exceptions -std=c++11 -D_Bool=bool -isystem "$LIBCXX_HERE" -isystem "$CXX_EXT/libcxx/include" -I "$CXX_EXT/libcxxabi/include" "${sysinc[@]}")
		else
			extra=(-std=gnu11 "${sysinc[@]}")
		fi
		if clang "${base_flags[@]}" "${extra[@]}" -MD -MF "$dest/$safe.d" -c "$LD/$s" -o "$dest/$safe.o" 2> "$dest/$safe.err"; then
			ok=$((ok + 1))
			echo "OK   $s"
		else
			fail=$((fail + 1))
			echo "FAIL $s: $(head -n 3 "$dest/$safe.err" | tr '\n' ' ')"
		fi
	done
	echo "SUMMARY: ok=$ok fail=$fail total=${#SRCS[@]}"
	[ "$ok" -gt 0 ] || return 1
	python3 -I - "$dest" "$SDK" "$cfg_dir" "$LD" "$LS/libc/include" "$RES" "$LIBCXX_HERE" "$CXX_EXT/libcxx/include" "$CXX_EXT/libcxxabi/include" "$dest" <<'PY'
import glob, os, sys
dest = os.path.realpath(sys.argv[1])
sdk = os.path.realpath(sys.argv[2]) if sys.argv[2] else ""
allowed = tuple(os.path.realpath(p).rstrip("/") + "/" for p in sys.argv[3:])
d_files = sorted(glob.glob(os.path.join(dest, "*.d")))
if not d_files:
    sys.exit("FAIL: no .d files generated")
leaks = []
for df in d_files:
    text = open(df, "r", encoding="utf-8").read().replace("\\\n", " ")
    for tok in text.split():
        if tok.endswith(":"):
            continue
        real = os.path.realpath(os.path.join(os.getcwd(), tok))
        if ".sdk/" in real or (sdk and real.startswith(sdk.rstrip("/") + "/")):
            leaks.append((df, tok, real))
        elif not real.startswith(allowed):
            leaks.append((df, tok, real))
if leaks:
    print("FAIL: disallowed header leaked into -MD:")
    for df, tok, real in leaks[:20]:
        print(f"  {os.path.basename(df)}: {tok} -> {real}")
    sys.exit(1)
PY
	[ "$ok" -ge 11 ] || { echo "FAIL: expected >= 11 compiled objects, got $ok"; return 1; }
}

compile_set "$HERE" "$OUT/obj"

python3 -I - "$LS/libSystem.tbd" "$LS/tbd_symbols.py" "$CXX_OUT" "$OUT" <<'PY'
import glob, pathlib, subprocess, sys
tbd, tbd_py, cxx_out, out = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]), pathlib.Path(sys.argv[3]), pathlib.Path(sys.argv[4])
avail = set(s.strip() for s in subprocess.check_output(["python3", "-I", str(tbd_py), str(tbd)], text=True).splitlines() if s.strip())
for lib in ("libc++abi.dylib", "libc++.1.dylib"):
    for ln in subprocess.check_output(["nm", "-gU", str(cxx_out / lib)], text=True).splitlines():
        parts = ln.split()
        if parts:
            avail.add(parts[-1])
objs = sorted(glob.glob(str(out / "obj" / "*.o")))
defined, undef = set(), set()
for o in objs:
    for ln in subprocess.check_output(["nm", "-gU", o], text=True).splitlines():
        parts = ln.split()
        if parts:
            defined.add(parts[-1])
    for ln in subprocess.check_output(["nm", "-u", o], text=True).splitlines():
        parts = ln.split()
        if parts:
            undef.add(parts[-1])
ext_missing = sorted(s for s in (undef - defined) if s not in avail)
(out / "defined_syms.txt").write_text("\n".join(sorted(defined)) + "\n")
(out / "missing_syms.txt").write_text("\n".join(ext_missing) + "\n")
print(f"SYMBOLS: objs={len(objs)} defined={len(defined)} undef_total={len(undef)} missing_external={len(ext_missing)}")
PY

MUT_DIR="$(mktemp -d "$OUT/mut.XXXXXX")"
trap 'rm -rf "$MUT_DIR"' EXIT
cp -R "$HERE/objc" "$HERE/os" "$HERE/dispatch" "$MUT_DIR/"
if compile_set "$MUT_DIR" "$MUT_DIR/obj" > "$MUT_DIR/mut.log" 2>&1; then
	echo "FAIL: mutation removing config/config_ac.h survived compile_probe"
	exit 1
fi
grep -qx 'SUMMARY: ok=0 fail=20 total=20' "$MUT_DIR/mut.log" || {
	echo "FAIL: mutation did not fail all 20 sources:"
	cat "$MUT_DIR/mut.log"
	exit 1
}
echo "ok: mutation removing config/config_ac.h failed compile_probe (SUMMARY: ok=0 fail=20 total=20)"
echo "libdispatch_compile_probe OK"

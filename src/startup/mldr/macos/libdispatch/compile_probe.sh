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
MIGCOM="${MIGCOM:-$(cd "$(dirname "$(xcrun -f mig)")/../libexec" && pwd -P)/migcom}"
SDK="${SDK-$(xcrun --sdk macosx --show-sdk-path 2>/dev/null || true)}"
SDK="${SDK%/}"

[ -d "$LD/src" ] || { echo "FAIL: missing darling-libdispatch in $EXT"; exit 2; }
[ -f "$CXX_OUT/libc++abi.dylib" ] && [ -f "$CXX_OUT/libc++.1.dylib" ] || { echo "FAIL: missing C++ runtime dylibs in $CXX_OUT"; exit 2; }
[ -d "$CXX_EXT/libcxx/include" ] && [ -d "$CXX_EXT/libcxxabi/include" ] || { echo "FAIL: missing CXX_EXT headers in $CXX_EXT"; exit 2; }
[ -x "$MIGCOM" ] || { echo "FAIL: missing executable migcom at $MIGCOM"; exit 2; }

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

check_deps() {
	local ddir="$1"
	shift
	python3 -I - "$ddir" "$SDK" "$@" <<'PY'
import glob, os, sys
ddir = os.path.realpath(sys.argv[1])
sdk = os.path.realpath(sys.argv[2]) if sys.argv[2] else ""
allowed = tuple(os.path.realpath(p).rstrip("/") + "/" for p in sys.argv[3:])
d_files = sorted(glob.glob(os.path.join(ddir, "*.d")))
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
}

compile_set() {
	local cfg_dir="$1" dest="$2"
	mkdir -p "$dest"
	rm -f "$dest"/*.o "$dest"/*.d "$dest"/*.err
	rm -rf "$dest/mig"
	local mig_inc=()
	if [ -d "$cfg_dir/mig_defs" ]; then
		mkdir -p "$dest/mig"
		clang -E -x c -arch arm64 -nostdinc -D__MACH30__ -MD -MF "$dest/mig/protocol.d" \
			-MT protocol.h -I "$cfg_dir/mig_defs" "$LD/src/protocol.defs" > "$dest/mig/protocol.i" || return 1
		check_deps "$dest/mig" "$cfg_dir/mig_defs" "$LD" || return 1
		"$MIGCOM" -header "$dest/mig/protocol.h" -sheader "$dest/mig/protocolServer.h" \
			-user "$dest/mig/protocolUser.c" -server "$dest/mig/protocolServer.c" \
			< "$dest/mig/protocol.i" || return 1
		mig_inc=(-I "$dest/mig")
	fi
	local base_flags=(
		-arch arm64 -mmacosx-version-min=11.0 -O2 -fPIC -w
		-nostdinc -nostdinc++
		-Dtypeof=__typeof__ -DDARLING -DPRIVATE -D__PTHREAD_EXPOSE_INTERNALS__ -D__BLOCKS__
		-Wno-int-conversion
		-D__DARWIN_UNIX03 -DDISPATCH_USE_DTRACE=0 -DDISPATCH_USE_INTERNAL_WORKQUEUE=1
		-DDISPATCH_USE_KEVENT_WORKQUEUE=0 -DDISPATCH_USE_KEVENT_WORKLOOP=0
		-DHAVE_PTHREAD_WORKQUEUE_QOS=0 -DVOUCHER_USE_MACH_VOUCHER=0
		-DDISPATCH_USE_WORKQUEUE_NARROWING=0 -DOS_ATOMIC_CONFIG_MEMORY_ORDER_DEPENDENCY=1
		-I "$cfg_dir" ${mig_inc[@]+"${mig_inc[@]}"} -I "$LD" -I "$LD/private" -I "$LD/src"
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
	if [ -d "$dest/mig" ]; then
		local mok=0 mfail=0 mf mbase
		for mf in "$dest/mig/protocolUser.c" "$dest/mig/protocolServer.c"; do
			mbase="$(basename "$mf" .c)"
			if clang "${base_flags[@]}" -std=gnu11 "${sysinc[@]}" -MD -MF "$dest/mig__$mbase.d" -c "$mf" -o "$dest/mig__$mbase.o" 2> "$dest/mig__$mbase.err"; then
				mok=$((mok + 1))
				echo "OK   mig/$mbase.c"
			else
				mfail=$((mfail + 1))
				echo "FAIL mig/$mbase.c: $(head -n 3 "$dest/mig__$mbase.err" | tr '\n' ' ')"
			fi
		done
		echo "MIG: ok=$mok fail=$mfail total=2"
		[ "$mok" -eq 2 ] || { echo "FAIL: expected 2 compiled MIG stubs, got $mok"; return 1; }
	fi
	[ "$ok" -gt 0 ] || return 1
	check_deps "$dest" "$cfg_dir" "$LD" "$LS/libc/include" "$RES" "$LIBCXX_HERE" "$CXX_EXT/libcxx/include" "$CXX_EXT/libcxxabi/include" "$dest" || return 1
	[ "$ok" -ge 20 ] || { echo "FAIL: expected >= 20 compiled objects, got $ok"; return 1; }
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
cp -R "$HERE/objc" "$HERE/os" "$HERE/dispatch" "$HERE/pthread.h" "$HERE/limits.h" "$HERE/stdio.h" "$HERE/stdlib.h" "$HERE/syslog.h" "$MUT_DIR/"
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

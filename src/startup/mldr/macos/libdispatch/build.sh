#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds the private arm64 libdispatch.dylib at Release -O2 from pinned Apache-2.0 darling-libdispatch
# (never vendored) against clean-room headers and our private libSystem.B.dylib (zero .sdk/ leaks).
# Env: EXT (darling-libdispatch parent), LS_OUT (dir with libSystem.B.dylib and tbd/libSystem.tbd),
#      CXX_EXT (the tree dyld-port/fetch.sh fills, default build-macos/dyld/ext), OUT (output dir), HAVE_MACH (default 1).
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
EXT="$(cd "${EXT:-$REPO/build-macos/userland-probe/ext}" && pwd -P)"
CXX_EXT="$(cd "${CXX_EXT:-$REPO/build-macos/dyld/ext}" && pwd -P)"
LS_OUT="$(cd "${LS_OUT:?LS_OUT must name dir containing libSystem.B.dylib and tbd/libSystem.tbd}" && pwd -P)"
OUT="${OUT:-$REPO/build-macos/libdispatch}"
HAVE_MACH="${HAVE_MACH:-1}"
if [ "$HAVE_MACH" = 1 ]; then
	MIGCOM="${MIGCOM:-$(cd "$(dirname "$(xcrun -f mig)")/../libexec" && pwd -P)/migcom}"
fi
. "$HERE/../libsystem/libc/shared_cache.sh"
refuse_shared "$OUT"
mkdir -p "$OUT"
OUT="$(cd -P "$OUT" && pwd -P)" # the directory mkdir made, also where OUT has ".." after a symlink

LD="$EXT/libdispatch"
LS="$REPO/src/startup/mldr/macos/libsystem"
LIBCXX_HERE="$REPO/src/startup/mldr/macos/libcxx"
RES="$(cd "$(clang -print-resource-dir)/include" && pwd -P)"
SDK="${SDK-$(xcrun --sdk macosx --show-sdk-path 2>/dev/null || true)}"
SDK="${SDK%/}"

. "$HERE/../host/host_arch.sh"
require_host_arch arm64 "the guest libdispatch is built and run by the arm64-native path"
[ -d "$LD/src" ] || { echo "FAIL: missing darling-libdispatch in $EXT" >&2; exit 2; }
[ -d "$CXX_EXT/libcxx/include" ] && [ -d "$CXX_EXT/libcxxabi/include" ] || { echo "FAIL: missing CXX_EXT headers in $CXX_EXT" >&2; exit 2; }
[ -f "$LS_OUT/libSystem.B.dylib" ] && [ -f "$LS_OUT/tbd/libSystem.tbd" ] || { echo "FAIL: missing private libSystem in $LS_OUT" >&2; exit 2; }
if [ "$HAVE_MACH" = 1 ]; then
	[ -x "$MIGCOM" ] || { echo "FAIL: missing executable migcom at $MIGCOM" >&2; exit 2; }
fi

W="$OUT/libdispatch-build"
OBJ="$W/obj"
mkdir -p "$OBJ"
rm -f "$OBJ"/*.o "$OBJ"/*.d "$OBJ"/*.err "$OUT/libdispatch.dylib" \
	"$W/libdispatch.aliases" "$W/imports.txt" "$W/exports.txt"
rm -rf "$OBJ/mig"

MIG_INC=()
COMPAT_INC=(-DDISPATCH_ALLOCATOR=0)
if [ "$HAVE_MACH" = 1 ]; then
	mkdir -p "$OBJ/mig"
	clang -E -x c -arch arm64 -nostdinc -D__MACH30__ -MD -MF "$OBJ/mig/protocol.d" \
		-MT protocol.h -I "$HERE/mig_defs" "$LD/src/protocol.defs" > "$OBJ/mig/protocol.i"
	python3 -I - "$OBJ/mig" "$SDK" "$HERE/mig_defs" "$LD" <<'PY'
import glob, os, sys
ddir = os.path.realpath(sys.argv[1])
sdk = os.path.realpath(sys.argv[2]) if sys.argv[2] else ""
allowed = tuple(os.path.realpath(p).rstrip("/") + "/" for p in sys.argv[3:])
leaks = []
for df in sorted(glob.glob(os.path.join(ddir, "*.d"))):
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
    sys.exit(f"FAIL: disallowed header leaked into MIG -MD: {leaks[:10]}")
PY
	"$MIGCOM" -header "$OBJ/mig/protocol.h" -sheader "$OBJ/mig/protocolServer.h" \
		-user "$OBJ/mig/protocolUser.c" -server "$OBJ/mig/protocolServer.c" \
		< "$OBJ/mig/protocol.i"
	MIG_INC=(-I "$OBJ/mig")
fi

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
	src/voucher.c
)
if [ "$HAVE_MACH" = 1 ]; then
	SRCS+=(src/mach.c)
fi

BLOCKS_SRCS=(
	src/BlocksRuntime/runtime.c
	src/BlocksRuntime/data.c
)

BASE_FLAGS=(
	-arch arm64 -mmacosx-version-min=11.0 -O2 -fPIC -DNDEBUG -w
	-nostdinc -nostdinc++
	-Dtypeof=__typeof__ -DDARLING -DPRIVATE -D__PTHREAD_EXPOSE_INTERNALS__ -D__BLOCKS__
	-Wno-int-conversion
	-D__DARWIN_UNIX03
	-DHAVE_MACH="$HAVE_MACH"
	${COMPAT_INC[@]+"${COMPAT_INC[@]}"}
	-DUSE_LIBDISPATCH_INIT_CONSTRUCTOR=1
	-DDISPATCH_USE_DTRACE=0
	-DDISPATCH_USE_INTERNAL_WORKQUEUE=1
	-DDISPATCH_USE_KEVENT_WORKQUEUE=0
	-DDISPATCH_USE_KEVENT_WORKLOOP=0
	-DHAVE_PTHREAD_WORKQUEUE_QOS=0
	-DVOUCHER_USE_MACH_VOUCHER=0
	-DDISPATCH_USE_WORKQUEUE_NARROWING=0
	-DOS_ATOMIC_CONFIG_MEMORY_ORDER_DEPENDENCY=1
	-I "$HERE" ${MIG_INC[@]+"${MIG_INC[@]}"} -I "$LD" -I "$LD/private" -I "$LD/src"
)
SYSINC=(-isystem "$LS/libc/include" -isystem "$RES")
OBJS=()

for s in "${SRCS[@]}"; do
	safe="${s//\//__}"
	if [[ "$s" == *.cpp ]]; then
		extra=(-fno-exceptions -fno-rtti -std=c++11 -D_Bool=bool
			-isystem "$LIBCXX_HERE" -isystem "$CXX_EXT/libcxx/include" -I "$CXX_EXT/libcxxabi/include"
			"${SYSINC[@]}")
	else
		extra=(-std=gnu11 "${SYSINC[@]}")
	fi
	if ! clang "${BASE_FLAGS[@]}" "${extra[@]}" -MD -MF "$OBJ/$safe.d" -c "$LD/$s" -o "$OBJ/$safe.o" 2> "$OBJ/$safe.err"; then
		echo "FAIL compile $s:" >&2
		cat "$OBJ/$safe.err" >&2
		exit 1
	fi
	OBJS+=("$OBJ/$safe.o")
done

for s in "${BLOCKS_SRCS[@]}"; do
	safe="${s//\//__}"
	if ! clang -arch arm64 -mmacosx-version-min=11.0 -O2 -fPIC -DNDEBUG -w -std=gnu11 \
		-nostdinc -DHAVE_OBJC=0 -D__BLOCKS__ \
		-I "$LD/src/BlocksRuntime" "${SYSINC[@]}" \
		-MD -MF "$OBJ/$safe.d" -c "$LD/$s" -o "$OBJ/$safe.o" 2> "$OBJ/$safe.err"; then
		echo "FAIL compile $s:" >&2
		cat "$OBJ/$safe.err" >&2
		exit 1
	fi
	OBJS+=("$OBJ/$safe.o")
done

if [ "$HAVE_MACH" = 1 ]; then
	for mf in "$OBJ/mig/protocolUser.c" "$OBJ/mig/protocolServer.c"; do
		mbase="$(basename "$mf" .c)"
		if ! clang "${BASE_FLAGS[@]}" -std=gnu11 "${SYSINC[@]}" \
			-MD -MF "$OBJ/mig__$mbase.d" -c "$mf" -o "$OBJ/mig__$mbase.o" 2> "$OBJ/mig__$mbase.err"; then
			echo "FAIL compile mig/$mbase.c:" >&2
			cat "$OBJ/mig__$mbase.err" >&2
			exit 1
		fi
		OBJS+=("$OBJ/mig__$mbase.o")
	done
fi

if ! clang -arch arm64 -mmacosx-version-min=11.0 -O2 -fPIC -DNDEBUG -Wall -Wextra -Werror -std=gnu11 \
	-DHAVE_MACH="$HAVE_MACH" -nostdinc -I "$HERE" "${SYSINC[@]}" \
	-MD -MF "$OBJ/glue.d" -c "$HERE/glue.c" -o "$OBJ/glue.o" 2> "$OBJ/glue.err"; then
	echo "FAIL compile glue.c:" >&2
	cat "$OBJ/glue.err" >&2
	exit 1
fi
OBJS+=("$OBJ/glue.o")

# Verify zero .sdk/ or outside-tree header leaks in -MD.
python3 -I - "$OBJ" "$SDK" "$HERE" "$LD" "$LS/libc/include" "$RES" "$LIBCXX_HERE" "$CXX_EXT/libcxx/include" "$CXX_EXT/libcxxabi/include" "$OBJ" <<'PY'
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
    print("FAIL: disallowed header leaked into -MD:", file=sys.stderr)
    for df, tok, real in leaks[:20]:
        print(f"  {os.path.basename(df)}: {tok} -> {real}", file=sys.stderr)
    sys.exit(1)
PY

python3 -I - "$LD/xcodeconfig/libdispatch.aliases" "$W/libdispatch.aliases" "${OBJS[@]}" <<'PY'
import pathlib, subprocess, sys
src_aliases, dst_aliases = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
defined = set()
for o in sys.argv[3:]:
    for ln in subprocess.check_output(["nm", "-gU", o], text=True).splitlines():
        parts = ln.split()
        if parts:
            defined.add(parts[-1])
kept = []
for ln in src_aliases.read_text().splitlines():
    s = ln.strip()
    if not s or s.startswith("#"):
        continue
    parts = s.split()
    if len(parts) == 2 and parts[0] in defined:
        kept.append(f"{parts[0]} {parts[1]}")
dst_aliases.write_text("\n".join(kept) + "\n")
PY

clang -arch arm64 -mmacosx-version-min=11.0 -dynamiclib -nostdlib \
	-install_name /usr/lib/libdispatch.dylib \
	-Wl,-alias_list,"$W/libdispatch.aliases" \
	-Wl,-no_fixup_chains -Wl,-not_for_dyld_shared_cache \
	-L"$LS_OUT/tbd" -lSystem \
	"${OBJS[@]}" -o "$OUT/libdispatch.dylib" 2> "$W/link.err" || {
		echo "FAIL link libdispatch.dylib:" >&2
		cat "$W/link.err" >&2
		exit 1
	}
codesign -s - -f "$OUT/libdispatch.dylib" 2> "$W/codesign.err" || {
	echo "FAIL codesign libdispatch.dylib:" >&2
	cat "$W/codesign.err" >&2
	exit 1
}

python3 -I - "$LS_OUT/tbd/libSystem.tbd" "$LS/tbd_symbols.py" "$OUT/libdispatch.dylib" "$W" "$HAVE_MACH" <<'PY'
import pathlib, subprocess, sys
tbd, tbd_py, dylib, w = map(pathlib.Path, sys.argv[1:5])
have_mach = sys.argv[5]
avail = set(s.strip() for s in subprocess.check_output(["python3", "-I", str(tbd_py), str(tbd)], text=True).splitlines() if s.strip())
imports = sorted(set(ln.split()[-1] for ln in subprocess.check_output(["nm", "-u", str(dylib)], text=True).splitlines() if ln.split()))
exports = sorted(set(ln.split()[-1] for ln in subprocess.check_output(["nm", "-gU", str(dylib)], text=True).splitlines() if ln.split()))
extra = [s for s in imports if s not in avail]
(w / "imports.txt").write_text("\n".join(imports) + "\n")
(w / "exports.txt").write_text("\n".join(exports) + "\n")
if extra:
    print("FAIL: imports not in private libSystem.tbd:", file=sys.stderr)
    for s in extra:
        print("  " + s, file=sys.stderr)
    sys.exit(1)
forbidden = {
    "_host_get_special_port",
    "_host_request_notification",
    "_mach_port_request_notification",
    "_mach_msg_destroy",
    "_mach_make_memory_entry_64",
    "_mach_vm_allocate",
    "_mach_vm_deallocate",
    "_thread_get_special_reply_port",
    "_thread_destruct_special_reply_port",
    "__dispatch_mach_special_reply_key",
    "___udivti3",
}
leaked = sorted(forbidden.intersection(exports))
if leaked:
    print("FAIL: hidden helper symbol(s) leaked into exports:", file=sys.stderr)
    for s in leaked:
        print("  " + s, file=sys.stderr)
    sys.exit(1)
expected_mach_imports = {
    "_host_get_special_port",
    "_host_request_notification",
    "_mach_port_request_notification",
    "_mach_msg_destroy",
    "_mach_make_memory_entry_64",
    "_mach_vm_allocate",
    "_mach_vm_deallocate",
    "_thread_get_special_reply_port",
    "_thread_destruct_special_reply_port",
}
if have_mach == "1":
    missing_mach = sorted(expected_mach_imports.difference(imports))
    if missing_mach:
        print("FAIL: expected Mach API import(s) from libSystem missing:", file=sys.stderr)
        for s in missing_mach:
            print("  " + s, file=sys.stderr)
        sys.exit(1)
print(f"built {dylib} ({len(imports)} imports, {len(exports)} exports)")
PY

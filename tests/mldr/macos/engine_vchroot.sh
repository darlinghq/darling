#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The vchroot escape rows through both engines, on x86_64, i386 and ppc guests (engine_vchroot.py, engine_vchroot_guest.c).
# Env: OUT, ARCHES, MUSL, LD64 and PPC_PREFIX (probes/toolchain/run.sh), FEX_OUT, PPC_OUT, JOBS.
# FEX_HOST and PPCG_HOST name engines that are built already; BUILD_ONLY=1 stops before the rows.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/engine_vchroot}"
MLDR="$REPO/src/startup/mldr/macos"
ARCHES="${ARCHES:-x86_64 i386 ppc}"
PPC_PREFIX="${PPC_PREFIX:-$REPO/build-macos/toolchain/prefix}"
LD64="${LD64:-$PPC_PREFIX/bin/powerpc-apple-darwin8-ld}"
export MUSL="${MUSL:-$REPO/build-macos/musl}" LD64
. "$MLDR/host/host_arch.sh"
require_host_arch arm64 "the guests run through the arm64-host engines"
mkdir -p "$OUT"
G="$HERE/engine_vchroot_guest.c"
CF=(-O1 -Wall -Werror -ffreestanding -fno-builtin -fno-stack-protector)

if [ -z "${FEX_HOST:-}" ] && [ "$ARCHES" != ppc ]; then
	env BUILD_ONLY=1 OUT="${FEX_OUT:-$REPO/build-macos/fex}" HOST_OUT="$OUT/fex" JOBS="${JOBS:-4}" "$REPO/src/startup/mldr/emu/fex/macos/run.sh" > "$OUT/fex.log" 2>&1 || { tail -30 "$OUT/fex.log"; exit 1; }
	FEX_HOST="$OUT/fex/fex_host"
fi

specs=()
for arch in $ARCHES; do
	d="$OUT/$arch"; mkdir -p "$d/tbd"
	case "$arch" in
	x86_64)
		"$MLDR/libsystem/build.sh" "$MLDR/libsystem" "$d" x86_64 > "$d/build.log" 2>&1 || { tail -30 "$d/build.log"; exit 1; }
		cp "$MLDR/libsystem/libSystem_x86_64.tbd" "$d/tbd/libSystem.tbd"
		clang -arch x86_64 "${CF[@]}" -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -Wl,-bind_at_load -L"$d/tbd" -lSystem "$G" -o "$d/esc"
		codesign -s - -f "$d/esc" "$d/libSystem.B.dylib" 2> /dev/null
		specs+=("$arch=$FEX_HOST,$d/esc,$d/libSystem.B.dylib") ;;
	i386)
		"$MLDR/libsystem/build.sh" "$MLDR/libsystem" "$d" i386 > "$d/build.log" 2>&1 || { tail -30 "$d/build.log"; exit 1; }
		clang -target i386-apple-macos10.6 "${CF[@]}" -c "$G" -o "$d/esc.o"
		"$LD64" -arch i386 -macosx_version_min 10.6 -e _main -bind_at_load -headerpad 0x1000 -o "$d/esc" "$d/esc.o" "$d/libSystem.B.dylib"
		specs+=("$arch=$FEX_HOST,$d/esc,$d/libSystem.B.dylib") ;;
	ppc)
		T="$PPC_PREFIX/bin/powerpc-apple-darwin8"; S="$HERE/ppcguest"
		PATH="$PPC_PREFIX/bin:$PATH"
		if [ -z "${PPCG_HOST:-}" ]; then
			env BUILD_ONLY=1 OUT="${PPC_OUT:-$REPO/build-macos/ppc}" PPC_EXTRA_TARGETS=ppcg_host JOBS="${JOBS:-4}" "$REPO/src/startup/mldr/emu/ppc/macos/run.sh" > "$OUT/ppc.log" 2>&1 || { tail -30 "$OUT/ppc.log"; exit 1; }
			PPCG_HOST="${PPC_OUT:-$REPO/build-macos/ppc}/build/ppcg_host"
		fi
		"$T-as" -arch ppc -o "$d/libsystem.o" "$S/libsystem_ppc.s"
		"$T-as" -arch ppc -o "$d/libsystem_exit.o" "$S/libsystem_exit_ppc.s"
		"$T-ld" -arch ppc -macosx_version_min 10.6 -dylib -install_name /usr/lib/libSystem.B.dylib -o "$d/libSystem.B.dylib" "$d/libsystem.o" "$d/libsystem_exit.o"
		"$T-as" -arch ppc -o "$d/crt.o" "$S/crt_ppc.s"
		"$T-gcc" -c "${CF[@]}" "$G" -o "$d/esc.o"
		"$T-ld" -arch ppc -macosx_version_min 10.6 -e start -o "$d/esc" "$d/crt.o" "$d/esc.o" "$d/libSystem.B.dylib"
		specs+=("$arch=$PPCG_HOST,$d/esc,$d/libSystem.B.dylib") ;;
	*) echo "FAIL: unknown arch $arch"; exit 2 ;;
	esac
done
[ -z "${BUILD_ONLY:-}" ] || { echo "${specs[@]}"; exit 0; }
python3 -I "$HERE/engine_vchroot.py" "$OUT" "${specs[@]}"

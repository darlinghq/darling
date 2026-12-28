#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Mach M5: PPC Mach translation unit test, PPC guest round trip with echo_service across cores, and 5 mutation probes.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
MLDR="$REPO/src/startup/mldr/macos"
MS="$MLDR/machsrv"
PPC_DIR="$REPO/src/startup/mldr/emu/ppc/macos"
PG="$HERE/ppcguest"
PPC_PREFIX="${PPC_PREFIX:-$REPO/build-macos/toolchain/prefix}"
CORES="${CORES:-interpreter cached jit}"
M5="$REPO/build-macos/mach_m5"
PPC_OUT="${PPC_OUT:-$REPO/build-macos/ppc}"
T=powerpc-apple-darwin8
mkdir -p "$M5/lib" "$M5/g"
[ "$(uname -m)" = "arm64" ] || { echo "FAIL: arm64 host expected"; exit 2; }
for t in gcc as ld nm; do [ -x "$PPC_PREFIX/bin/$T-$t" ] || { echo "FAIL: $PPC_PREFIX/bin/$T-$t missing"; exit 2; }; done
export PATH="$PPC_PREFIX/bin:$PATH"

bound() { perl -e 'alarm 30; exec @ARGV' -- "$@"; }

echo "== 1. build and run ppc_mach_unit (-O2)"
clang -arch arm64 -O2 -Wall -Wextra -Werror -Wcast-align -Wstrict-aliasing=2 \
	-I"$MLDR" -I"$REPO/src/startup/mldr" "$MLDR/ppc_mach.c" "$MLDR/guest_sys.c" "$MLDR/winalloc.c" "$MLDR/gmem.c" "$HERE/ppc_mach_unit.c" -o "$M5/ppc_mach_unit"
bound "$M5/ppc_mach_unit"

echo "== 2. build echo_service (-O2), ppcg_host (Release), PPC libSystem (55 exports), and mach_m5_guest (-O2)"
clang -arch arm64 -O2 -Wall -Werror -I"$MS" "$MS/test/echo_service.c" "$MS/machsrv.c" "$MS/xpc_dict.c" "$MS/xpc_lookup.c" "$MS/proxy.c" -o "$M5/echo_service"
codesign -s - -f "$M5/echo_service" 2>/dev/null

build_ppcg() { # MLDR_DIR OUT_DIR
	BUILD_ONLY=1 OUT="$2" PPC_EXTRA_TARGETS=ppcg_host PPCG_MLDR_DIR="$1" \
		DOLPHIN_PPC_SRC="${DOLPHIN_PPC_SRC:-}" JOBS="${JOBS:-4}" "$PPC_DIR/run.sh" >"$2.build" 2>&1 || { tail -30 "$2.build"; return 1; }
}
build_ppcg "$MLDR" "$PPC_OUT"
HOST="$PPC_OUT/build/ppcg_host"

"$T-as" -arch ppc -o "$M5/lib/libsystem.o" "$PG/libsystem_ppc.s"
"$T-as" -arch ppc -o "$M5/lib/libsystem_exit.o" "$PG/libsystem_exit_ppc.s"
"$T-ld" -arch ppc -macosx_version_min 10.6 -dylib -install_name /usr/lib/libSystem.B.dylib -o "$M5/lib/libSystem.B.dylib" "$M5/lib/libsystem.o" "$M5/lib/libsystem_exit.o"
LIB="$M5/lib/libSystem.B.dylib"
want="___error __exit _access _chdir _close _dup _dup2 _exit _fcntl _fstat _ftruncate _getcwd _getegid _getentropy _geteuid _getgid _getpid _getppid _gettimeofday _getuid _ioctl _issetugid _kill _lseek _lstat _mach_msg _mach_port_allocate _mach_port_deallocate _mach_port_insert_right _mach_port_mod_refs _mach_reply_port _mach_task_self _mkdir _mmap _mprotect _munmap _nanosleep _open _openat _pipe _pread _pwrite _read _readlink _readv _rename _rmdir _sched_yield _stat _umask _unlink _vm_allocate _vm_deallocate _write _writev "
[ "$("$T-nm" -gU "$LIB" | awk '{print $3}' | sort | tr '\n' ' ')" = "$want" ] || { "$T-nm" -gU "$LIB"; echo "FAIL: export set differs"; exit 4; }
[ -z "$("$T-nm" -u "$LIB")" ] || { echo "FAIL: libSystem has undefined symbols"; exit 4; }

"$T-as" -arch ppc -o "$M5/g/crt.o" "$PG/crt_ppc.s"
"$T-gcc" -c -O2 -Wall -Wextra -Werror -ffreestanding -fno-builtin -fno-stack-protector -I"$PG" "$PG/mach_m5_guest.c" -o "$M5/g/mach_m5_guest.o"
"$T-ld" -arch ppc -macosx_version_min 10.6 -e start -pagezero_size 0x4000 -o "$M5/g/mach_m5_guest" "$M5/g/crt.o" "$M5/g/mach_m5_guest.o" "$LIB"
echo "ok: built ppc_mach_unit, echo_service, ppcg_host, libSystem (55 exports), and mach_m5_guest at -O2"

run_echo() { # HOST_BIN CORE OUTPRE
	local bin="$1" core="$2" pre="$3" rc=0
	DARLING_PPC_CORE="$core" DARWIN_PPC_INTERPRETED_HITS=0 bound "$M5/echo_service" "$bin" --libsystem "$LIB" "$M5/g/mach_m5_guest" >"$pre.out" 2>"$pre.err" || rc=$?
	[ "$rc" = 0 ] || return 1
	grep -qx 'child_exit=0' "$pre.err" || return 1
	grep -q '^ppcg_host: host arch=arm64 rosetta_translated=0 ' "$pre.err" || return 1
	if [ "$core" != interpreter ]; then
		local blocks
		blocks="$(sed -n 's/^ppcg_host: translated_blocks=\([0-9]*\) .*/\1/p' "$pre.err")"
		[ "${blocks:-0}" -gt 0 ] 2>/dev/null || return 1
	fi
	for k in task_ok port_ok vm_ok mig_ok lookup_ok denied_ok echo_ok; do
		grep -qx "$k=1" "$pre.out" || return 1
	done
}

echo "== 3. echo_service round trip across cores ($CORES)"
for core in $CORES; do
	run_echo "$HOST" "$core" "$M5/run_$core" || { echo "FAIL: core $core"; cat "$M5/run_$core.out" "$M5/run_$core.err"; exit 4; }
	echo "  ok: core $core passed (task, port, vm, MIG 3409/-303, lookup, denied 0x44e, echo)"
done

echo "== 4. mutation probes (interpreter core)"
MUT_DIRTY=0
restore_ppcg() {
	if [ "$MUT_DIRTY" = 1 ]; then
		build_ppcg "$MLDR" "$PPC_OUT" >/dev/null 2>&1 || true
		MUT_DIRTY=0
	fi
}
trap restore_ppcg EXIT
mut_ppc() { # NAME WANT_ZERO_KEY SED_EXPR
	local name="$1" want0="$2" expr="$3" md="$M5/msrc_$1"
	rm -rf "$md"; cp -R "$MLDR" "$md"
	sed -i '' -e "$expr" "$md/ppc_mach.c"
	cmp -s "$MLDR/ppc_mach.c" "$md/ppc_mach.c" && { echo "FAIL: mutation $name changed nothing"; exit 6; }
	MUT_DIRTY=1
	build_ppcg "$md" "$PPC_OUT" || { echo "FAIL: mutation $name did not build"; exit 6; }
	if run_echo "$HOST" interpreter "$M5/mut_$name"; then
		echo "FAIL: mutation $name survived"; exit 6
	fi
	grep -qx 'child_exit=1' "$M5/mut_$name.err" && grep -qx "$want0=0" "$M5/mut_$name.out" || {
		echo "FAIL: mutation $name failed unexpectedly"; cat "$M5/mut_$name.out" "$M5/mut_$name.err"; exit 6;
	}
	echo "  ok: mutation '$name' caught ($want0=0, child_exit=1)"
}

mut_ppc no_hdr_swap echo_ok 's/uint32_t id_u = be32(gbuf + 20);/uint32_t id_u = 0;/'
mut_ppc no_desc_swap lookup_ok 's/put32_be(gbuf + off, d\.name);/memcpy(gbuf + off, \&d.name, 4);/'
mut_ppc no_ndr_swap mig_ok 's/ppc_mach_ndr_swap_u32(hbuf + 24, 1, 1);/(void)hbuf;/'
mut_ppc vm_alloc_no_be vm_ok 's/put32_be(ctx->win + args\[1\], (uint32_t)at);/{ uint32_t v_ = (uint32_t)at; memcpy(ctx->win + args[1], \&v_, 4); }/'
mut_ppc port_alloc_no_be port_ok 's/put32_be(ctx->win + args\[2\], name);/memcpy(ctx->win + args[2], \&name, 4);/'
build_ppcg "$MLDR" "$PPC_OUT" || { echo "FAIL: restore unmutated ppcg_host"; exit 6; }
MUT_DIRTY=0

strays="$(ps -axo pid=,command= | grep -F "$M5/" | grep -v grep || true)"
[ -z "$strays" ] || { echo "FAIL: M5 stray processes: $strays"; exit 3; }
echo "mach_m5 OK"

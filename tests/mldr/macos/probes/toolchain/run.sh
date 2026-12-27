#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Probe: build i386 and ppc Mach-O executables and dylibs on arm64 macOS with Darling's cctools-port ld64 (+ GCC for ppc C).
# Env: OUT, JOBS (4), LLVM (bin dir), BUILD_GCC=1 (fetch+build pinned GCC 16.2 into OUT), PPC_GCC, PPC_HOST (ppc_host from ppc/run.sh).
# BUILD_GCC=1 needs Homebrew gmp, mpfr, libmpc under /opt/homebrew/opt (override with GMP_PREFIX, MPFR_PREFIX, MPC_PREFIX).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/toolchain}"
JOBS="${JOBS:-4}"
LLVM="${LLVM:-/opt/homebrew/opt/llvm/bin}"
PIN=538a29944ca9140a32806fb7108aae1fe67b9f34 # src/external/cctools-port gitlink of darlinghq/darling
T=powerpc-apple-darwin8
. "$HERE/../../../../../src/startup/mldr/macos/host/host_arch.sh"
require_host_arch arm64 "the probes run arm64 host tools"
for t in git clang make file otool; do command -v "$t" >/dev/null || { echo "FAIL: $t not found"; exit 2; }; done
. "$HERE/../../../../../src/startup/mldr/macos/libsystem/libc/shared_cache.sh"
refuse_shared "$OUT"
mkdir -p "$OUT"
fail=0; skipped=""
check() { echo "FAIL: $*"; fail=1; }

SRC="$OUT/cctools-port"
if [ ! -f "$SRC/.pinned" ]; then
	# a dir without the stamp is a failed or foreign clone: never reuse it, never delete it
	[ ! -e "$SRC" ] && [ ! -e "$SRC.partial" ] || { echo "FAIL: $SRC or $SRC.partial exists without a pin stamp; move it away"; exit 1; }
	git clone -q https://github.com/darlinghq/cctools-port.git "$SRC.partial"
	git -C "$SRC.partial" checkout -q "$PIN"
	: >"$SRC.partial/.pinned"
	mv "$SRC.partial" "$SRC"
fi
[ "$(git -C "$SRC" rev-parse HEAD)" = "$PIN" ] && [ -z "$(git -C "$SRC" status --porcelain --untracked-files=no)" ] || { echo "FAIL: $SRC is not a clean checkout of $PIN; move it away"; exit 1; }

PFX="$OUT/prefix"; BLD="$OUT/build"
if [ ! -x "$PFX/bin/$T-ld" ]; then
	mkdir -p "$BLD"
	(cd "$BLD" && CC=clang CXX=clang++ CFLAGS="-O2 -g0" CXXFLAGS="-O2 -g0" "$SRC/cctools/configure" --prefix="$PFX" \
		--target="$T" --disable-lto-support --disable-xar-support --disable-tapi-support >configure.log 2>&1)
	for d in libstuff libmacho ar as misc ld64; do
		make -C "$BLD/$d" -j"$JOBS" >"$BLD/make-$d.log" 2>&1 || { tail -30 "$BLD/make-$d.log"; exit 1; }
	done
	# With Apple clang 17, -O2 breaks Options::parse (every -macosx_version_min is "malformed"); cause unknown, -O0 works.
	rm -f "$BLD/ld64/src/ld/ld-Options.o"
	make -C "$BLD/ld64/src/ld" CXXFLAGS="-O0 -g0 -std=c++0x -stdlib=libc++" ld-Options.o >"$BLD/make-opt.log" 2>&1
	make -C "$BLD/ld64/src/ld" -j"$JOBS" >>"$BLD/make-opt.log" 2>&1
	for d in ar as misc ld64; do make -C "$BLD/$d" install >"$BLD/install-$d.log" 2>&1; done
fi

GCC_VERSION=16.2.0 # pin and sha256 are those of darlinghq/darling tools/ppc-toolchain/versions.env
GCC_SHA256=e6738e29597f733270731aa90600f37ffdc045079dfc27ec7e8192cc81085c3e
if [ "${BUILD_GCC:-0}" = 1 ] && [ ! -x "$PFX/bin/$T-gcc" ]; then
	command -v curl >/dev/null && command -v shasum >/dev/null || { echo "FAIL: curl and shasum needed for BUILD_GCC"; exit 2; }
	GMP_PREFIX="${GMP_PREFIX:-/opt/homebrew/opt/gmp}"; MPFR_PREFIX="${MPFR_PREFIX:-/opt/homebrew/opt/mpfr}"; MPC_PREFIX="${MPC_PREFIX:-/opt/homebrew/opt/libmpc}"
	for d in "$GMP_PREFIX" "$MPFR_PREFIX" "$MPC_PREFIX"; do [ -d "$d/include" ] || { echo "FAIL: BUILD_GCC needs gmp, mpfr and libmpc; $d/include is missing (Homebrew, or set GMP_PREFIX, MPFR_PREFIX, MPC_PREFIX)"; exit 2; }; done
	mkdir -p "$OUT/gcc-dl" "$OUT/gcc-src" "$OUT/gcc-build"
	[ -f "$OUT/gcc-dl/gcc.tar.xz" ] || curl -fsSL -o "$OUT/gcc-dl/gcc.tar.xz" "https://ftp.gnu.org/gnu/gcc/gcc-$GCC_VERSION/gcc-$GCC_VERSION.tar.xz"
	[ "$(shasum -a 256 "$OUT/gcc-dl/gcc.tar.xz" | cut -d' ' -f1)" = "$GCC_SHA256" ] || { echo "FAIL: gcc tarball sha256 mismatch"; exit 1; }
	[ -f "$OUT/gcc-src/.extracted" ] || { tar -xf "$OUT/gcc-dl/gcc.tar.xz" -C "$OUT/gcc-src" && touch "$OUT/gcc-src/.extracted"; }
	(cd "$OUT/gcc-build" && export PATH="$PFX/bin:$PATH" && { [ -f Makefile ] || "$OUT/gcc-src/gcc-$GCC_VERSION/configure" \
		--target="$T" --prefix="$PFX" --enable-languages=c --enable-host-shared --disable-bootstrap --disable-shared --disable-nls \
		--disable-multilib --disable-lto --disable-libsanitizer --disable-libssp --disable-libgomp --disable-libatomic \
		--disable-libquadmath --disable-libstdcxx --disable-libitm --disable-libvtv --disable-libcc1 --disable-libcody \
		--disable-fixincludes --without-headers --with-as="$PFX/bin/$T-as" --with-ld="$PFX/bin/$T-ld" \
		--with-gmp=$GMP_PREFIX --with-mpfr=$MPFR_PREFIX --with-mpc=$MPC_PREFIX --with-isl=no \
		>configure.log 2>&1; } && make -j"$JOBS" all-gcc >make.log 2>&1 && make install-gcc >install.log 2>&1) || { echo "FAIL: gcc build, see $OUT/gcc-build"; exit 1; }
fi
[ -z "${PPC_GCC:-}" ] && [ -x "$PFX/bin/$T-gcc" ] && PPC_GCC="$PFX/bin/$T-gcc"
LD="$PFX/bin/$T-ld"; AS="$PFX/bin/$T-as"; DYLDINFO="$PFX/bin/$T-dyldinfo"
W="$OUT/work"; mkdir -p "$W"; cd "$W"
ldx() { "$LD" "$@" 2>ld.err || { cat ld.err; echo "FAIL: ld $*"; exit 1; }; }

echo "== i386: Apple clang object + stub, static link with the open ld64 (and the Xcode ld when present)"
clang -target i386-apple-darwin10 -ffreestanding -nostdinc -c "$HERE/main.c" -o main_i386.o
clang -target i386-apple-darwin10 -c "$HERE/start_i386.s" -o start_i386.o
ldx -arch i386 -static -e _start -o hello_i386 start_i386.o main_i386.o
file hello_i386 | grep -q "Mach-O executable i386" || check "i386 static executable"
otool -l hello_i386 | grep -q LC_UNIXTHREAD || check "i386: no LC_UNIXTHREAD"
otool -h hello_i386 | tail -2
if /usr/bin/ld -arch i386 -static -e _start -o hello_i386_xcode start_i386.o main_i386.o 2>/dev/null; then # optional comparison only
	echo "xcode ld also links i386: $(file -b hello_i386_xcode)"
fi

echo "== ppc: C compile, then static link at 0x4000 (the harness wants 16K-aligned segments, no __PAGEZERO)"
if [ -n "${PPC_GCC:-}" ]; then
	"$PPC_GCC" -S -O1 -ffreestanding -nostdinc "$HERE/main.c" -o main_ppc.s; echo "compiler: $("$PPC_GCC" --version | head -1)"
else
	echo "WARNING: no PPC_GCC (use BUILD_GCC=1): LLVM fallback, SVR4 conventions, NOT Darwin-ABI-correct, smoke test only"
	"$LLVM/clang" -target powerpc-unknown-linux-gnu -ffreestanding -nostdinc -S -emit-llvm -O1 "$HERE/main.c" -o main_ppc.ll
	"$LLVM/llc" -mtriple=powerpc-apple-darwin8 -filetype=asm main_ppc.ll -o main_ppc.s
	sed -i '' -E -e '/\.(type|size|ident|file)|GNU-stack|macosx_version_min|^\.text:/d' -e 's/li ([0-9]+),/li r\1,/' main_ppc.s
	echo "compiler: $("$LLVM/llc" --version | sed -n 's/^.*LLVM version/LLVM/p') asm (fallback)"
fi
"$AS" -arch ppc -o main_ppc.o main_ppc.s
"$AS" -arch ppc -o start_ppc.o "$HERE/start_ppc.s"
ldx -arch ppc -static -e start -pagezero_size 0 -image_base 0x4000 -segalign 0x4000 -o hello_ppc start_ppc.o main_ppc.o
file hello_ppc | grep -q "Mach-O executable ppc" || check "ppc static executable"
otool -h hello_ppc | tail -2
if [ -n "${PPC_HOST:-}" ] && [ -x "$PPC_HOST" ]; then
	for core in interpreter jit; do
		rc=0; out="$(DARLING_PPC_CORE=$core "$PPC_HOST" hello_ppc 2>/dev/null)" || rc=$?
		{ [ "$out" = "hi ppc!" ] && [ "$rc" = 7 ]; } && echo "ppc_host $core: ok (stdout '$out', exit 7)" || check "ppc_host $core: '$out' rc=$rc"
	done
else
	echo "PPC_HOST not set: ppc run SKIPPED (build it with src/startup/mldr/emu/ppc/macos/run.sh)"; skipped=" (ppc run skipped)"
fi

echo "== dylibs: install name, dependent dylib, rebase and bind records"
# ppc: classic format (no LC_DYLD_INFO): indirect symbol table, __picsymbolstub1, relocation records
"$AS" -arch ppc -o dep_ppc.o "$HERE/dep_ppc.s"; "$AS" -arch ppc -o lib_ppc.o "$HERE/lib_ppc.s"
printf '\t.text\n\t.globl dyld_stub_binding_helper\ndyld_stub_binding_helper:\n\tblr\n' >dylib1_ppc.s; "$AS" -arch ppc -o dylib1_ppc.o dylib1_ppc.s
printf '\t.text\n\t.globl dyld_stub_binder\ndyld_stub_binder:\n\tblr\n' >sys_ppc.s; "$AS" -arch ppc -o sys_ppc.o sys_ppc.s
ldx -arch ppc -dylib -macosx_version_min 10.5 -install_name /usr/lib/libSystem.B.dylib -o libSystem_ppc.dylib sys_ppc.o
ldx -arch ppc -dylib -macosx_version_min 10.5 -install_name /usr/lib/libdep.dylib -current_version 1.2.3 -o libdep_ppc.dylib dep_ppc.o
ldx -arch ppc -dylib -macosx_version_min 10.5 -install_name /usr/lib/libtest.dylib -o libtest_ppc.dylib dylib1_ppc.o lib_ppc.o libdep_ppc.dylib libSystem_ppc.dylib
otool -l libtest_ppc.dylib | grep -A2 LC_ID_DYLIB | grep -q "/usr/lib/libtest.dylib" || check "ppc: LC_ID_DYLIB"
otool -l libtest_ppc.dylib | grep -q LC_DYLD_INFO && check "ppc: unexpected LC_DYLD_INFO"
"$DYLDINFO" -rebase -bind -lazy_bind libtest_ppc.dylib | grep -q "libdep.*_ext" || check "ppc: no bind of _ext"
# i386: classic at 10.5 (needs the open ld64), compressed LINKEDIT info at 10.6 and later
clang -target i386-apple-darwin10 -c "$HERE/dep_i386.s" -o dep_i386.o; clang -target i386-apple-darwin10 -c "$HERE/lib_i386.s" -o lib_i386.o
printf '\t.text\n\t.globl dyld_stub_binder\ndyld_stub_binder:\n\tret\n' >sys_i386.s; clang -target i386-apple-darwin10 -c sys_i386.s -o sys_i386.o
printf '\t.text\n\t.globl dyld_stub_binding_helper\ndyld_stub_binding_helper:\n\tret\n' >dylib1_i386.s; clang -target i386-apple-darwin10 -c dylib1_i386.s -o dylib1_i386.o
ldx -arch i386 -dylib -macosx_version_min 10.6 -install_name /usr/lib/libSystem.B.dylib -o libSystem_i386.dylib sys_i386.o
ldx -arch i386 -dylib -macosx_version_min 10.6 -install_name /usr/lib/libdep.dylib -current_version 1.2.3 -o libdep_i386.dylib dep_i386.o libSystem_i386.dylib
ldx -arch i386 -dylib -macosx_version_min 10.5 -install_name /usr/lib/libtest.dylib -o libtest_i386_classic.dylib dylib1_i386.o lib_i386.o libdep_i386.dylib libSystem_i386.dylib
ldx -arch i386 -dylib -macosx_version_min 10.6 -install_name /usr/lib/libtest.dylib -o libtest_i386.dylib lib_i386.o libdep_i386.dylib libSystem_i386.dylib
otool -l libtest_i386_classic.dylib | grep -q LC_DYLD_INFO && check "i386 10.5: unexpected LC_DYLD_INFO"
otool -l libtest_i386.dylib | grep -q LC_DYLD_INFO_ONLY || check "i386 10.6: no LC_DYLD_INFO_ONLY"
"$DYLDINFO" -rebase -bind -lazy_bind libtest_i386.dylib | grep -q "libdep.*_ext" || check "i386: no bind of _ext"
echo "ppc dylib records:"; "$DYLDINFO" -rebase -bind -lazy_bind libtest_ppc.dylib | sed 's/^/  /'
[ "$fail" = 0 ] && echo "PASS$skipped (dylibs built and inspected, not loaded; i386 not run)" || exit 1

#!/usr/bin/env bash
# Build the powerpc-apple-darwin8 cross toolchain that DARLING_PPC needs (see README.md).
#
#   build.sh STAGE...      stages run in the order given: fetch cctools gcc-stage1
#
# Environment (all optional):
#   PPC_TC_PREFIX        install prefix, default $HOME/ppc-toolchain. GCC bakes it in, so a cached
#                        toolchain must be restored to the same path.
#   PPC_TC_WORK          source and build trees, default $HOME/ppc-toolchain-work
#   PPC_TC_JOBS          make parallelism, default nproc
#   PPC_TC_CCTOOLS_PORT  the cctools-port checkout, default <repo>/src/external/cctools-port
set -euo pipefail

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
repo=$(cd "$here/../.." && pwd)
# shellcheck source=versions.env
. "$here/versions.env"

PREFIX=${PPC_TC_PREFIX:-$HOME/ppc-toolchain}
WORK=${PPC_TC_WORK:-$HOME/ppc-toolchain-work}
JOBS=${PPC_TC_JOBS:-$(nproc)}
CCTOOLS_PORT=${PPC_TC_CCTOOLS_PORT:-$repo/src/external/cctools-port}

# Host objects stay small: the stage 1 GCC build tree is about 220 MB at -O2 -g0 and several GB at -g.
HOST_FLAGS="-O2 -g0"
MIN_MEM_MB=4096

die() { echo "build.sh: $*" >&2; exit 1; }

# df and free are called by name, so a test can shadow them with exported shell functions.
avail_disk_mb() { LC_ALL=C df -Pm "$1" | awk 'NR == 2 { print $4 }'; }
avail_mem_mb() { LC_ALL=C free -m | awk '/^Mem:/ { print $7 }'; }

need_resources() { # stage min_disk_mb [min_mem_mb]
	local stage=$1 min_disk=$2 min_mem=${3:-$MIN_MEM_MB} dir avail
	mkdir -p "$WORK" "$PREFIX"
	for dir in "$WORK" "$PREFIX"; do
		avail=$(avail_disk_mb "$dir")
		[[ $avail =~ ^[0-9]+$ ]] || die "cannot read the free disk space of $dir"
		((avail >= min_disk)) || die "$stage needs $min_disk MB free on $dir, only $avail MB is"
	done
	avail=$(avail_mem_mb)
	[[ $avail =~ ^[0-9]+$ ]] || die "cannot read the available memory"
	((avail >= min_mem)) || die "$stage needs $min_mem MB of available memory, only $avail MB is"
}

need_tools() {
	local tool
	for tool in "$@"; do
		command -v "$tool" >/dev/null || die "missing host tool: $tool"
	done
}

check_settings() {
	[[ $PREFIX == /* && $WORK == /* ]] || die "PPC_TC_PREFIX and PPC_TC_WORK must be absolute paths"
	[[ $PREFIX != *[[:space:]]* && $WORK != *[[:space:]]* ]] || die "PPC_TC_PREFIX and PPC_TC_WORK must not contain whitespace"
	[[ $JOBS =~ ^[1-9][0-9]*$ ]] || die "PPC_TC_JOBS must be a positive integer, got '$JOBS'"
}

file_hash() { # algorithm file
	"$1sum" <"$2" | cut -d' ' -f1
}

verify_gcc_tarball() {
	[[ $(file_hash sha256 "$1") == "$GCC_SHA256" ]] || return 1
	[[ $(file_hash sha512 "$1") == "$GCC_SHA512" ]] || return 1
}

gcc_tarball() { echo "$WORK/dl/gcc-$GCC_VERSION.tar.xz"; }

stage_fetch() {
	need_tools curl sha256sum sha512sum
	need_resources fetch 500 0
	local tar url part
	tar=$(gcc_tarball)
	mkdir -p "$WORK/dl"
	if [[ -e $tar ]]; then
		verify_gcc_tarball "$tar" || die "checksum mismatch for the existing $tar; inspect it and remove it yourself"
		echo "fetch: $tar already present and verified"
		return
	fi
	part=$tar.part
	for url in $GCC_URLS; do
		echo "fetch: $url"
		if ! curl --fail --silent --show-error --location --proto '=https' --proto-redir '=https' --tlsv1.2 \
			--retry 3 --connect-timeout 30 --max-time 900 --max-filesize 200000000 --output "$part" "$url"; then
			rm -f "$part"
			continue
		fi
		if verify_gcc_tarball "$part"; then
			mv "$part" "$tar"
			echo "fetch: verified sha256 and sha512 of $tar"
			return
		fi
		rm -f "$part"
		echo "fetch: checksum mismatch for $url" >&2
	done
	die "no mirror served a gcc-$GCC_VERSION.tar.xz with the pinned checksums"
}

# The superproject gitlink is the only pin: the checkout must be exactly that commit.
check_cctools_pin() {
	local want have top
	want=$(git -C "$repo" ls-files -s -- src/external/cctools-port | awk '$1 == "160000" { print $2 }')
	[[ -n $want ]] || die "$repo has no src/external/cctools-port gitlink"
	top=$(git -C "$CCTOOLS_PORT" rev-parse --show-toplevel 2>/dev/null) || die "$CCTOOLS_PORT is not a git checkout (git submodule update --init src/external/cctools-port)"
	[[ $top == "$(cd "$CCTOOLS_PORT" && pwd -P)" ]] || die "$CCTOOLS_PORT is not the top of its own git checkout, the submodule is not initialised"
	have=$(git -C "$CCTOOLS_PORT" rev-parse HEAD)
	[[ $have == "$want" ]] || die "cctools-port is at $have but the superproject pins $want"
	[[ -z $(git -C "$CCTOOLS_PORT" status --porcelain --untracked-files=no) ]] || die "cctools-port has local modifications"
	echo "cctools: source at pinned $want"
}

stage_cctools() {
	need_tools git awk make clang clang++
	need_resources cctools 1000
	check_cctools_pin
	local src=$CCTOOLS_PORT/cctools bld=$WORK/cctools-build dir
	mkdir -p "$bld"
	cd "$bld"
	# cctools-port configure accepts only clang.
	CC=clang CXX=clang++ CFLAGS=$HOST_FLAGS CXXFLAGS=$HOST_FLAGS "$src/configure" --prefix="$PREFIX" --target="$TARGET" \
		--disable-lto-support --disable-xar-support --disable-tapi-support
	# libobjc2 is otool's Objective-C runtime on a non-Darwin host.
	for dir in libobjc2 libstuff libmacho ar as misc otool ld64; do
		make -C "$dir" -j"$JOBS"
	done
	for dir in libobjc2 ar as misc otool ld64; do
		make -C "$dir" install
	done
}

stage_gcc_stage1() {
	need_tools tar xz make gcc g++
	need_resources gcc-stage1 3000
	[[ -x $PREFIX/bin/$TARGET-as && -x $PREFIX/bin/$TARGET-ld ]] || die "run the cctools stage first: $PREFIX/bin/$TARGET-{as,ld} missing"
	local tar libdir libgcc src=$WORK/src/gcc-$GCC_VERSION bld=$WORK/gcc-stage1-build
	tar=$(gcc_tarball)
	[[ -e $tar ]] || die "run the fetch stage first: $tar missing"
	verify_gcc_tarball "$tar" || die "checksum mismatch for $tar"
	if [[ ! -e $src/.extracted ]]; then
		mkdir -p "$WORK/src"
		tar -xf "$tar" -C "$WORK/src"
		touch "$src/.extracted"
	fi
	mkdir -p "$bld"
	cd "$bld"
	# The cross assembler must be on PATH for the target libgcc build.
	export PATH=$PREFIX/bin:$PATH
	CFLAGS=$HOST_FLAGS CXXFLAGS=$HOST_FLAGS CFLAGS_FOR_TARGET="-O2 -g0" "$src/configure" \
		--target="$TARGET" --prefix="$PREFIX" --enable-languages=c --disable-bootstrap \
		--disable-shared --disable-nls --disable-multilib --disable-lto --disable-libsanitizer \
		--disable-libssp --disable-libgomp --disable-libatomic --disable-libquadmath \
		--disable-libstdcxx --disable-libitm --disable-libvtv --disable-libcc1 --disable-libcody \
		--disable-fixincludes --without-headers --with-as="$PREFIX/bin/$TARGET-as"
	# Only libgcc.a: the full all-target-libgcc also wants darwin's shared-library parts
	# (libemutls_w.a needs emutls_s.o), which a --disable-shared stage cannot build.
	make -j"$JOBS" all-gcc configure-target-libgcc
	# No target headers yet: the stack-execute helper cannot include <sys/mman.h> (use its empty
	# variant) and the unwinder cannot include <string.h> or <pthread.h> (leave it out; the final
	# GCC stage builds the full libgcc).
	rm -f "$TARGET/libgcc/enable-execute-stack.c" # a link left by an earlier attempt would be kept
	make -C "$TARGET/libgcc" -j"$JOBS" enable_execute_stack=enable-execute-stack-empty.c LIB2ADDEH= libgcc.a
	make install-gcc
	# -print-libgcc-file-name prints a bare name until the file exists, so take the directory from
	# -print-file-name=include, then check the driver finds the installed file.
	libdir=$(dirname "$("$PREFIX/bin/$TARGET-gcc" -print-file-name=include)")
	[[ $libdir == "$PREFIX"/* ]] || die "unexpected GCC library directory '$libdir'"
	install -m 644 "$TARGET/libgcc/libgcc.a" "$libdir/libgcc.a"
	"$PREFIX/bin/$TARGET-ranlib" "$libdir/libgcc.a"
	libgcc=$("$PREFIX/bin/$TARGET-gcc" -print-libgcc-file-name)
	[[ $libgcc == "$libdir/libgcc.a" && -f $libgcc ]] || die "the driver reports libgcc at '$libgcc', not $libdir/libgcc.a"
}

stages=(fetch cctools gcc-stage1)

main() {
	local stage known
	[[ $# -gt 0 ]] || die "usage: build.sh STAGE... (stages: ${stages[*]})"
	for stage in "$@"; do
		known=0
		for s in "${stages[@]}"; do [[ $s == "$stage" ]] && known=1; done
		((known)) || die "unknown stage '$stage' (stages: ${stages[*]})"
	done
	check_settings
	for stage in "$@"; do
		echo "== $stage"
		"stage_${stage//-/_}"
	done
}

main "$@"

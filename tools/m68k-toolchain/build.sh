#!/usr/bin/env bash
# Build the m68k-elf assembler, linker and objcopy from a pinned GNU binutils release (see README.md).
#
#   build.sh [PREFIX]      fetch, verify, build and install m68k-elf-as, m68k-elf-ld and m68k-elf-objcopy
#
# PREFIX defaults to $M68K_TC_PREFIX, then $HOME/opt/m68k-toolchain. Environment (all optional):
#   M68K_TC_PREFIX   install prefix (the argument wins)
#   M68K_TC_WORK     download, source and build trees, default $HOME/.cache/m68k-toolchain
#   M68K_TC_JOBS     make parallelism, default nproc
#   M68K_TC_KEEP_BUILD=1  keep the source and build trees after a successful install (the tarball is always kept)
set -euo pipefail

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
# shellcheck source=versions.env
. "$here/versions.env"
# shellcheck source=../lib/fetch-verify.sh
. "$here/../lib/fetch-verify.sh"

PREFIX=${1:-${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}}
WORK=${M68K_TC_WORK:-$HOME/.cache/m68k-toolchain}
JOBS=${M68K_TC_JOBS:-$(nproc)}
HOST_FLAGS="-O2 -g0"
MIN_DISK_MB=2000
MIN_MEM_MB=2048

check_settings() {
	[[ $PREFIX == /* && $WORK == /* ]] || die "the prefix and M68K_TC_WORK must be absolute paths"
	[[ $PREFIX$WORK != *[[:space:]]* ]] || die "the prefix and M68K_TC_WORK must not contain whitespace"
	[[ $JOBS =~ ^[1-9][0-9]*$ ]] || die "M68K_TC_JOBS must be a positive integer, got '$JOBS'"
}

# The prefix is created only at install, so a failed build leaves none behind: the guard measures the disk it will be on.
nearest_existing() {
	local dir=$1
	while [[ ! -d $dir ]]; do dir=$(dirname "$dir"); done
	echo "$dir"
}

main() {
	check_settings
	need_tools curl tar xz make gcc install sha256sum sha512sum
	mkdir -p "$WORK"
	require_resources build "$MIN_DISK_MB" "$MIN_MEM_MB" "$WORK" "$(nearest_existing "$PREFIX")"

	local tarball=$WORK/dl/binutils-$BINUTILS_VERSION.tar.xz src=$WORK/src/binutils-$BINUTILS_VERSION bld id tool args
	# shellcheck disable=SC2086 # BINUTILS_URLS is a space-separated list
	fetch_verified "$tarball" "$BINUTILS_SHA256" "$BINUTILS_SHA512" 100000000 $BINUTILS_URLS

	if [[ ! -e $src/.extracted ]]; then
		[[ ! -e $src ]] || die "$src exists but its extraction did not finish; inspect it and remove it yourself"
		mkdir -p "$WORK/src"
		tar -xf "$tarball" -C "$WORK/src"
		touch "$src/.extracted"
	fi

	# Only the assembler, linker and objcopy are wanted: no gprof, gprofng, linker plugin support, NLS or zstd.
	args=(--target="$TARGET" --prefix="$PREFIX" --disable-nls --disable-werror --disable-gprof --disable-gprofng
		--disable-plugins --without-zstd --without-debuginfod)
	# The directory name carries a digest of every configure input, so a changed prefix never reuses a configured tree.
	id=$(printf '%s\n' "$HOST_FLAGS" "${args[@]}" | sha256sum | cut -c1-12)
	bld=$WORK/build/binutils-$BINUTILS_VERSION-$id
	mkdir -p "$bld"
	cd "$bld"
	if [[ ! -e Makefile ]]; then
		CFLAGS=$HOST_FLAGS CXXFLAGS=$HOST_FLAGS "$src/configure" "${args[@]}"
	fi
	make -j"$JOBS" all-gas all-ld all-binutils

	# A failure from here on can leave a partial install in the prefix; a rerun overwrites it.
	mkdir -p "$PREFIX"
	make install-gas install-ld
	install -m 755 binutils/objcopy "$PREFIX/bin/$TARGET-objcopy"
	for tool in as ld objcopy; do
		[[ -x $PREFIX/bin/$TARGET-$tool ]] || die "the build did not install $PREFIX/bin/$TARGET-$tool"
	done

	if [[ ${M68K_TC_KEEP_BUILD:-} != 1 ]]; then
		# These two trees are created by this script and by nothing else.
		cd "$WORK"
		rm -rf -- "$src" "$bld"
	fi
	echo "build: installed $TARGET-{as,ld,objcopy} into $PREFIX/bin"
}

main

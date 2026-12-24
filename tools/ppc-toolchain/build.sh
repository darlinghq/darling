#!/usr/bin/env bash
# Build the powerpc-apple-darwin8 cross toolchain that DARLING_PPC needs (see README.md).
#
#   build.sh STAGE...      stages run in the order given: fetch cctools gcc-stage1 sysroot gcc-final normalise
#   build.sh sysroot-submodules
#                          prints the submodules the SDK headers link into, which the sysroot stage needs
#
# Environment (all optional):
#   PPC_TC_PREFIX        install prefix, default $HOME/ppc-toolchain. GCC bakes it in, so a cached
#                        toolchain must be restored to the same path.
#   PPC_TC_WORK          source and build trees, default $HOME/ppc-toolchain-work
#   PPC_TC_JOBS          make parallelism, default nproc
#   PPC_TC_CCTOOLS_PORT  the cctools-port checkout, default <repo>/src/external/cctools-port
#   PPC_TC_REPO          the Darling checkout that supplies the SDK headers, cmake/ppc and the cctools-port
#                        pin, default the one this script is in
set -euo pipefail

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
repo=${PPC_TC_REPO:-$(cd "$here/../.." && pwd)}
# shellcheck source=versions.env
. "$here/versions.env"
# shellcheck source=../lib/fetch-verify.sh
. "$here/../lib/fetch-verify.sh"

PREFIX=${PPC_TC_PREFIX:-$HOME/ppc-toolchain}
WORK=${PPC_TC_WORK:-$HOME/ppc-toolchain-work}
JOBS=${PPC_TC_JOBS:-$(nproc)}
CCTOOLS_PORT=${PPC_TC_CCTOOLS_PORT:-$repo/src/external/cctools-port}
SYSROOT=$PREFIX/sysroot
SDK_INCLUDE=Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include

# Host objects stay small: the stage 1 GCC build tree is about 220 MB at -O2 -g0 and several GB at -g.
HOST_FLAGS="-O2 -g0"
MIN_MEM_MB=4096

need_resources() { # stage min_disk_mb [min_mem_mb]
	mkdir -p "$WORK" "$PREFIX"
	require_resources "$1" "$2" "${3:-$MIN_MEM_MB}" "$WORK" "$PREFIX"
}

check_settings() {
	[[ $PREFIX == /* && $WORK == /* && $repo == /* ]] || die "PPC_TC_PREFIX, PPC_TC_WORK and PPC_TC_REPO must be absolute paths"
	[[ $PREFIX$WORK$repo != *[[:space:]]* ]] || die "PPC_TC_PREFIX, PPC_TC_WORK and the repository path must not contain whitespace"
	[[ $JOBS =~ ^[1-9][0-9]*$ ]] || die "PPC_TC_JOBS must be a positive integer, got '$JOBS'"
}

verify_gcc_tarball() { verify_tarball "$1" "$GCC_SHA256" "$GCC_SHA512"; }

gcc_tarball() { echo "$WORK/dl/gcc-$GCC_VERSION.tar.xz"; }

stage_fetch() {
	need_tools curl sha256sum sha512sum
	need_resources fetch 500 0
	# shellcheck disable=SC2086 # GCC_URLS is a space-separated list
	fetch_verified "$(gcc_tarball)" "$GCC_SHA256" "$GCC_SHA512" 200000000 $GCC_URLS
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

# The digest of the patches in patches/, which are applied to the GCC sources in name order.
patches_digest() {
	local f
	for f in "$here"/patches/*.patch; do
		if [[ -e $f ]]; then printf '%s %s\n' "$(sha256sum <"$f" | cut -c1-64)" "${f##*/}"; fi
	done | sha256sum | cut -c1-64
}

# Unpacks the verified tarball once and applies the patches; the stages share the tree because none of them builds
# in it. A tree patched with other patches is not reused.
extract_gcc() {
	local tar src=$WORK/src/gcc-$GCC_VERSION f digest
	tar=$(gcc_tarball)
	[[ -e $tar ]] || die "run the fetch stage first: $tar missing"
	verify_gcc_tarball "$tar" || die "checksum mismatch for $tar"
	digest=$(patches_digest)
	if [[ ! -e $src/.extracted ]]; then
		[[ ! -e $src ]] || die "$src exists but its extraction did not finish; inspect it and remove it yourself"
		mkdir -p "$WORK/src"
		tar -xf "$tar" -C "$WORK/src"
		for f in "$here"/patches/*.patch; do
			[[ -e $f ]] || continue
			echo "gcc: applying ${f##*/}"
			patch -d "$src" -p1 --forward --batch <"$f" || die "${f##*/} does not apply to gcc-$GCC_VERSION"
		done
		echo "$digest" >"$src/.patches"
		touch "$src/.extracted"
	fi
	[[ $(cat "$src/.patches" 2>/dev/null) == "$digest" ]] ||
		die "$src was patched with other patches than tools/ppc-toolchain/patches; remove it and run again"
}

stage_gcc_stage1() {
	need_tools tar xz make gcc g++ sha256sum cut patch
	need_resources gcc-stage1 3000
	[[ -x $PREFIX/bin/$TARGET-as && -x $PREFIX/bin/$TARGET-ld ]] || die "run the cctools stage first: $PREFIX/bin/$TARGET-{as,ld} missing"
	local libdir libgcc src=$WORK/src/gcc-$GCC_VERSION bld=$WORK/gcc-stage1-build
	extract_gcc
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

# The submodules the SDK headers link into (about 90 of them, found from the links so the list cannot go
# stale), one path per line. A link into a plain directory of the superproject needs nothing checked out.
sysroot_submodules() {
	local inc=$repo/$SDK_INCLUDE gitlinks
	need_tools find git awk realpath xargs sort
	[[ -d $inc ]] || die "$inc does not exist"
	gitlinks=$(git -C "$repo" ls-files -s | awk '$1 == "160000" { print $4 }')
	# realpath without -s follows chains of links (IOKit -> System/.../Headers -> a submodule) as far as they exist. The
	# links of the SDK are listed, and then the broken ones among all the links reached through its directory links
	# (find -L): the files of a checked-out submodule that are links into another one.
	{ find "$inc" -type l -print0; find -L "$inc" -type l -print0; } | xargs -0 -r realpath -m --relative-to="$repo" |
		awk -v gitlinks="$gitlinks" 'BEGIN { n = split(gitlinks, g, "\n") }
			{ for (i = 1; i <= n; i++) if (index($0 "/", g[i] "/") == 1) { print g[i]; next } }' | sort -u
}

# Digest of everything in the sysroot, so that a changed header or stub gets its own GCC build directory.
sysroot_digest() {
	(cd "$SYSROOT" && { find . -type f -print0 | sort -z | xargs -0 sha256sum; find . -type l -printf '%p -> %l\n' | sort; } | sha256sum | cut -d' ' -f1)
}

# What GCC and its target libraries are built against: the SDK headers of the tree, dereferenced (most of them are
# symlinks into submodules), and stubs for what the link needs from the system. Nothing from a Mac OS X install is used.
# The stub libSystem and libgcc_s export nothing: the GCC stage links with -undefined dynamic_lookup, and the symbols that the
# resulting libraries do import are checked against an allowlist by smoke.sh.
stage_sysroot() {
	need_tools cp find git awk realpath xargs sort
	need_resources sysroot 500 0
	local t=$PREFIX/bin/$TARGET inc=$repo/$SDK_INCLUDE broken stub=$WORK/sysroot-stubs name
	[[ -x $t-as && -x $t-ld ]] || die "run the cctools stage first: $t-{as,ld} missing"
	[[ -d $inc ]] || die "$inc does not exist"
	broken=$(find -L "$inc" -type l -printf '%P\n')
	[[ -z $broken ]] || die "$(wc -l <<<"$broken") SDK headers link into submodules that are not checked out, for example $(head -3 <<<"$broken" | tr '\n' ' '): run git submodule update --init --recursive \$($0 sysroot-submodules)"
	mkdir -p "$SYSROOT/usr/include" "$SYSROOT/usr/lib" "$stub"
	cp -rL --no-preserve=mode,ownership "$inc/." "$SYSROOT/usr/include/"
	cp -r --no-preserve=mode,ownership "$repo/cmake/ppc/include/." "$SYSROOT/usr/include/"

	printf '\t.text\n\t.globl _darling_ppc_toolchain_libsystem_stub\n_darling_ppc_toolchain_libsystem_stub:\n\tblr\n' >"$stub/libsystem.s"
	printf '\t.text\n\t.globl start\nstart:\n\tbl _main\n\t.globl dyld_stub_binding_helper\ndyld_stub_binding_helper:\n\tblr\n' >"$stub/crt1.s"
	printf '\t.text\n\t.globl dyld_stub_binding_helper\ndyld_stub_binding_helper:\n\tblr\n' >"$stub/dylib1.s"
	for name in libsystem crt1 dylib1; do
		"$t-as" -arch ppc -o "$stub/$name.o" "$stub/$name.s"
	done
	"$t-ld" -arch ppc -dylib -macosx_version_min 10.4 -install_name /usr/lib/libSystem.B.dylib \
		-compatibility_version 1.0.0 -current_version 1.0.0 -o "$SYSROOT/usr/lib/libSystem.B.dylib" "$stub/libsystem.o"
	# The driver adds -lSystemStubs (-lSystemStubs_profile with -pg) to every link for a deployment target from 10.3 to 10.6
	# (gcc/config/rs6000/darwin.h); Mac OS X had legacy symbols there. The configure links of the GCC libraries go through the driver.
	for name in libSystemStubs libSystemStubs_profile; do
		"$t-ar" rc "$SYSROOT/usr/lib/$name.a" "$stub/libsystem.o"
		"$t-ranlib" "$SYSROOT/usr/lib/$name.a"
	done
	# The driver links -lgcc_s.10.4 (10.5: .10.5) for the unwinder when a C++ link needs shared libgcc and the
	# minimum version is below 10.6; on those systems that is /usr/lib/libgcc_s.1.dylib, which GCC does not build.
	printf '\t.text\n\t.globl _darling_ppc_toolchain_libgcc_s_stub\n_darling_ppc_toolchain_libgcc_s_stub:\n\tblr\n' >"$stub/libgcc_s.s"
	"$t-as" -arch ppc -o "$stub/libgcc_s.o" "$stub/libgcc_s.s"
	"$t-ld" -arch ppc -dylib -macosx_version_min 10.4 -install_name /usr/lib/libgcc_s.1.dylib \
		-compatibility_version 1.0.0 -current_version 1.0.0 -o "$SYSROOT/usr/lib/libgcc_s.1.dylib" "$stub/libgcc_s.o"
	ln -sf libgcc_s.1.dylib "$SYSROOT/usr/lib/libgcc_s.10.4.dylib"
	ln -sf libgcc_s.1.dylib "$SYSROOT/usr/lib/libgcc_s.10.5.dylib"
	# the other libraries that Mac OS X 10.4 and 10.5 made links to libSystem
	for name in libSystem libc libm libdl libpthread libinfo libpoll; do
		ln -sf libSystem.B.dylib "$SYSROOT/usr/lib/$name.dylib"
	done
	cp "$stub/crt1.o" "$SYSROOT/usr/lib/crt1.o"
	cp "$stub/dylib1.o" "$SYSROOT/usr/lib/dylib1.o"
	cp "$stub/dylib1.o" "$SYSROOT/usr/lib/bundle1.o"
	[[ -f $SYSROOT/usr/include/stdio.h && -f $SYSROOT/usr/include/ppc_intrinsics.h ]] || die "the sysroot has no stdio.h or ppc_intrinsics.h"
	echo "sysroot: $SYSROOT ($(find "$SYSROOT/usr/include" -type f | wc -l) headers, digest $(sysroot_digest))"
}

# The final GCC: C, C++, Objective-C and Objective-C++, with the shared libgcc and libstdc++ built against the
# sysroot. No libobjc: Darling has objc4. The directory name carries a digest of every input, so a changed
# configuration never reuses a stale build tree.
stage_gcc_final() {
	need_tools tar xz make gcc g++ sha256sum cut patch
	need_resources gcc-final 6000
	local t=$PREFIX/bin/$TARGET src=$WORK/src/gcc-$GCC_VERSION bld id tflags ldflags args overrides digest
	[[ -x $t-as && -x $t-ld ]] || die "run the cctools stage first: $t-{as,ld} missing"
	[[ -f $SYSROOT/usr/include/stdio.h && -f $SYSROOT/usr/include/stdlib.h && -f $SYSROOT/usr/lib/libSystem.B.dylib && -f $SYSROOT/usr/lib/crt1.o ]] ||
		die "run the sysroot stage first: $SYSROOT is incomplete"
	extract_gcc
	# The darling-gcc-compat.h force-include is what the ppc slice is compiled with: the SDK headers are written for clang.
	tflags="-O2 -g0 -include $repo/cmake/ppc/darling-gcc-compat.h"
	# The stub libSystem has no symbols, so every link of the GCC build must accept undefined ones (and the install names
	# must be able to grow back to a longer path, see the normalise stage).
	ldflags="-Wl,-undefined,dynamic_lookup -Wl,-headerpad_max_install_names"
	# libcody stays on: cc1plus links it (the C-only stage 1 GCC disables it)
	args=(--target="$TARGET" --prefix="$PREFIX" --with-sysroot="$SYSROOT" --with-native-system-header-dir=/usr/include
		--with-as="$t-as" --with-ld="$t-ld" --with-gxx-include-dir="$PREFIX/$TARGET/include/c++/$GCC_VERSION"
		--enable-languages=c,c++,objc,obj-c++ --enable-shared --disable-bootstrap --disable-multilib --disable-nls
		--disable-lto --disable-werror --disable-libstdcxx-pch --disable-libsanitizer --disable-libssp
		--disable-libgomp --disable-libatomic --disable-libquadmath --disable-libitm --disable-libvtv
		--disable-libcc1 --disable-fixincludes)
	# Answers of the configure scripts of gcc, libgcc and libstdc++, exported because the top-level configure does not run
	# them: the make that follows does. The stub libSystem exports nothing and links accept undefined symbols, so a check
	# that only links finds every function; these are the ones that are no use here:
	#   gcc_cv_sys_sdt_h                  the SDK has <sys/sdt.h> (DTrace probes), which only knows x86 and arm, and libgcc's
	#                                     unwinder includes it when it is there
	#   secure_getenv                     glibc only, not declared by the headers: libstdc++ does not compile with it
	#   __cxa_thread_atexit[_impl]        not in the system library of Mac OS X 10.5: libstdc++ brings its own
	#   _aligned_malloc, _wfopen          Windows only
	#   finite                            not declared by the headers (c_locale.cc would use it if strtof were absent)
	overrides=(gcc_cv_sys_sdt_h=no ac_cv_func_secure_getenv=no ac_cv_func___cxa_thread_atexit_impl=no
		ac_cv_func___cxa_thread_atexit=no ac_cv_func__aligned_malloc=no ac_cv_func__wfopen=no ac_cv_func_finite=no)
	export "${overrides[@]}"
	digest=$(sysroot_digest) || die "cannot digest $SYSROOT"
	id=$(printf '%s\n' "$tflags" "$ldflags" "${args[@]}" "${overrides[@]}" "$digest" "$(sha256sum <"$repo/cmake/ppc/darling-gcc-compat.h")" "$(patches_digest)" | sha256sum | cut -c1-12)
	bld=$WORK/gcc-final-build-$id
	mkdir -p "$bld"
	cd "$bld"
	echo "gcc-final: build directory $bld"
	export PATH=$PREFIX/bin:$PATH
	if [[ ! -e Makefile ]]; then
		CFLAGS=$HOST_FLAGS CXXFLAGS=$HOST_FLAGS CFLAGS_FOR_TARGET=$tflags CXXFLAGS_FOR_TARGET=$tflags LDFLAGS_FOR_TARGET=$ldflags \
			"$src/configure" "${args[@]}"
	fi
	make -j"$JOBS" all-gcc all-target-libgcc all-target-libstdc++-v3
	make install-gcc install-target-libgcc install-target-libstdc++-v3
	local f
	for f in "libexec/gcc/$TARGET/$GCC_VERSION/cc1" "libexec/gcc/$TARGET/$GCC_VERSION/cc1plus" "libexec/gcc/$TARGET/$GCC_VERSION/cc1obj" \
		"libexec/gcc/$TARGET/$GCC_VERSION/cc1objplus" "bin/$TARGET-g++" "lib/gcc/$TARGET/$GCC_VERSION/libgcc.a" \
		"lib/gcc/$TARGET/$GCC_VERSION/libgcc_eh.a" "lib/gcc/$TARGET/$GCC_VERSION/libgcov.a" "lib/gcc/$TARGET/$GCC_VERSION/include/unwind.h" \
		"$TARGET/lib/libgcc_s.1.1.dylib" "$TARGET/lib/libstdc++.6.dylib" "$TARGET/include/c++/$GCC_VERSION/vector"; do
		[[ -e $PREFIX/$f ]] || die "gcc-final did not install $PREFIX/$f"
	done
}

# Sets the install names the libstdcxx CHANGE rules and the ppc slice expect (@executable_path/<name>; the build
# names them after the install directory), strips the host binaries and writes the manifest.
stage_normalise() {
	need_tools find strip head sha256sum sort xargs awk
	need_resources normalise 200 0
	local lib=$PREFIX/$TARGET/lib t=$PREFIX/bin/$TARGET lib_file id dep deps f
	[[ -x $t-install_name_tool && -x $t-otool && -f $lib/libgcc_s.1.1.dylib ]] || die "run the gcc-final stage first"
	for lib_file in "$lib"/*.dylib; do
		[[ -L $lib_file ]] && continue # the real file is visited under its own name
		id=$("$t-otool" -D "$lib_file" | tail -n 1)
		if [[ $id == "$PREFIX"/* ]]; then
			"$t-install_name_tool" -id "@executable_path/${id##*/}" "$lib_file"
		else
			[[ $id == @executable_path/* ]] || die "$lib_file has the install name '$id', which is neither under $PREFIX nor normalised"
		fi
		# the dependencies, minus the first line of otool -L for a dylib, which is its own name
		deps=$("$t-otool" -L "$lib_file" | awk 'NR > 1 { print $1 }') || die "otool -L failed on $lib_file"
		while read -r dep; do
			[[ $dep == "$PREFIX"/* ]] || continue
			"$t-install_name_tool" -change "$dep" "@executable_path/${dep##*/}" "$lib_file"
		done <<<"$deps"
	done
	# only the host's binaries: the target's archives and dylibs must not be touched by the host strip
	while IFS= read -r -d '' f; do
		if [[ $(head -c 4 "$f") == $'\x7fELF' ]]; then strip --strip-unneeded "$f"; fi
	done < <(find "$PREFIX/bin" "$PREFIX/libexec" -type f -print0)
	{
		echo "# ppc-toolchain manifest: $TARGET, GCC $GCC_VERSION (tarball sha256 $GCC_SHA256)"
		echo "# cctools-port $(git -C "$repo" ls-files -s -- src/external/cctools-port | awk '{ print $2 }')"
		(cd "$PREFIX" && find . -type f ! -name manifest.txt -print0 | sort -z | xargs -0 sha256sum)
		(cd "$PREFIX" && find . -type l -printf 'link %p -> %l\n' | sort)
	} >"$PREFIX/manifest.txt"
	echo "normalise: $(wc -l <"$PREFIX/manifest.txt") manifest lines"
}

stages=(fetch cctools gcc-stage1 sysroot gcc-final normalise)

main() {
	local stage known
	[[ $# -gt 0 ]] || die "usage: build.sh STAGE... (stages: ${stages[*]}) or build.sh sysroot-submodules"
	if [[ $1 == sysroot-submodules ]]; then
		[[ $# -eq 1 ]] || die "sysroot-submodules takes no other argument"
		sysroot_submodules
		return
	fi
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

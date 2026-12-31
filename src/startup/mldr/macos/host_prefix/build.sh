#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# build.sh OUT: writes the install prefix OUT/prefix of stand-in libraries for cocotron's host-mode configure and link: the real
# headers of the pinned releases (PROVENANCE.md), fat arm64 + x86_64 guest dylibs that abort by name (or return a failure
# value, decisions.tsv), and the pkg-config files. Nothing but OUT is written.
# Env: COCOTRON (a cocotron checkout; the uses lists are regenerated from it, else the committed ones are used),
#      DL (the download directory, default OUT/dl), HP_DECISIONS (another decisions.tsv, for the mutation tests),
#      DARLING_ROOT (a guest root that must not hold the Inter system font, see below),
#      LS_TBD_<ARCH> (link stub of the private libSystem for an arch of targets.tsv, default: the one in libsystem/).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
MACOS="$(cd "$HERE/.." && pwd)"
mkdir -p "${1:?usage: build.sh OUT}"
OUT="$(cd "$1" && pwd -P)"
P="$OUT/prefix"
# targets.tsv: the guest architectures, their minimum macOS version and the link stub of the private libSystem for each
ARCHS=($(grep -v '^#' "$HERE/targets.tsv" | cut -f1))
for a in "${ARCHS[@]}"; do
	case "$a" in arm64|x86_64) ;; *) echo "FAIL: host_prefix assumes LP64 arches (arm64, x86_64), got $a" >&2; exit 2 ;; esac
done
tgt() { echo "$1-apple-macos$(awk -F'\t' -v a="$1" '$1 == a { print $2 }' "$HERE/targets.tsv")"; }
tbd_for() { # the stub for arch $1: LS_TBD_<ARCH> (upper case), else the one in libsystem/
	local v="LS_TBD_$(echo "$1" | tr a-z A-Z)"
	if [ -n "${!v:-}" ]; then echo "${!v}"; else echo "$MACOS/libsystem/$(awk -F'\t' -v a="$1" '$1 == a { print $3 }' "$HERE/targets.tsv")"; fi
}
for a in "${ARCHS[@]}"; do [ -f "$(tbd_for "$a")" ] || { echo "FAIL: missing libSystem link stub $(tbd_for "$a")" >&2; exit 2; }; done

# the system font of Darling is Inter, installed with it (src/fonts/CMakeLists.txt): with the stand-in FreeType in a root that has
# it, the first system-font lookup aborts in FT_Init_FreeType (O2Font_freetype.m systemFaces). DARLING_ROOT: the guest root to check.
[ -z "${DARLING_ROOT:-}" ] || [ ! -e "$DARLING_ROOT/usr/share/darling/fonts/Inter" ] ||
	{ echo "FAIL: $DARLING_ROOT holds usr/share/darling/fonts/Inter: the stand-in FreeType aborts on it" >&2; exit 2; }

"$HERE/fetch.sh" "${DL:-$OUT/dl}" "$OUT/src"
rm -rf "$P" "$OUT/gen" "$OUT/obj"
"$HERE/install_headers.sh" "$OUT/src" "$P"
USES="$HERE/uses"
if [ -n "${COCOTRON:-}" ]; then USES="$OUT/uses"; python3 -I "$HERE/uses.py" "$COCOTRON" "$USES"; fi
python3 -I "$HERE/inventory.py" "$P" "$USES" "$OUT/gen/inv" "$MACOS/libsystem/libc/include" "$(tgt "${ARCHS[0]}")"
python3 -I "$HERE/gen_stubs.py" "$OUT/gen/inv" "$OUT/gen/stubs"

mkdir -p "$P/lib/pkgconfig" "$OUT/obj"
for a in "${ARCHS[@]}"; do
	mkdir -p "$OUT/obj/ls-$a"
	# the x86_64 stub lists every export but dyld_stub_binder, which the linker wants for a dylib with lazy binding
	python3 -I "$HERE/tbd_stub.py" "$(tbd_for "$a")" "$OUT/obj/ls-$a/libSystem.tbd"
done

mkdylib() { # mkdylib SOURCE STEM INSTALL_NAME VERSION: lib/lib<STEM>.dylib, fat, from one C file
	local slices=() a
	for a in "${ARCHS[@]}"; do
		clang -target "$(tgt "$a")" -O2 -fPIC -ffreestanding -fno-builtin -fno-stack-protector -Wall -Werror \
			-dynamiclib -nostdlib -Wl,-no_fixup_chains -Wl,-not_for_dyld_shared_cache \
			-install_name "$3" -compatibility_version "$4" -current_version "$4" \
			-L"$OUT/obj/ls-$a" -lSystem "$1" -o "$OUT/obj/$2-$a.dylib"
		slices+=("$OUT/obj/$2-$a.dylib")
	done
	lipo -create "${slices[@]}" -output "$P/lib/lib$2.dylib"
	codesign -s - -f "$P/lib/lib$2.dylib" 2> /dev/null
}
while IFS=$'\t' read -r pkg stem install compat _rest; do
	case "$pkg" in '#'*|'') continue ;; esac
	mkdylib "$OUT/gen/stubs/$pkg.c" "$stem" "$install" "$compat"
done < "$HERE/headers.tsv"
ln -sf libpng.dylib "$P/lib/libpng16.dylib"
# the wrap_elf name of libdbus-1 is libdbus; dyld finds a dependency by this leaf name when DYLD_LIBRARY_PATH names the prefix
ln -sf libdbus-1.dylib "$P/lib/libdbus.dylib"
# zlib has the install name of the system one, which a macOS host also has: the leaf name makes DYLD_LIBRARY_PATH win in tests
ln -sf libz.dylib "$P/lib/libz.1.dylib"

pc() { # pc FILE NAME DESCRIPTION VERSION LIBS CFLAGS [REQUIRES]
	{
		printf 'prefix=${pcfiledir}/../..\nlibdir=${prefix}/lib\nincludedir=${prefix}/include\n\n'
		printf 'Name: %s\nDescription: %s\nVersion: %s\n' "$2" "$3" "$4"
		[ -z "${7:-}" ] || printf 'Requires: %s\n' "$7"
		printf 'Libs: -L${libdir} %s\nCflags: %s\n' "$5" "$6"
	} > "$P/lib/pkgconfig/$1.pc"
}
pc libpng16 libpng "PNG library (host_prefix stand-in)" 1.6.47 -lpng16 '-I${includedir}/libpng16'
pc freetype2 FreeType2 "FreeType (host_prefix stand-in)" 26.2.20 -lfreetype '-I${includedir}/freetype2'
pc fontconfig Fontconfig "Font configuration (host_prefix stand-in)" 2.16.0 -lfontconfig '-I${includedir}' freetype2
pc dbus-1 dbus "D-Bus (host_prefix stand-in)" 1.16.2 -ldbus-1 '-I${includedir}/dbus-1.0 -I${libdir}/dbus-1.0/include'
pc zlib zlib "zlib (host_prefix stand-in)" 1.3.1 -lz '-I${includedir}'
pc libjpeg libjpeg "JPEG library (host_prefix stand-in)" 3.0.4 -ljpeg '-I${includedir}'
pc libtiff-4 libtiff "TIFF library (host_prefix stand-in)" 4.7.0 -ltiff '-I${includedir}'
echo "built $P"

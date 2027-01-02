#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# build.sh ARCH OUT [LIB...]: the picture and font libraries behind Onyx2D, CoreGraphics and CoreText, as Mach-O code for a guest of ARCH
# (arm64 or x86_64) on a macOS host. On Linux these are ELF libraries behind wrap_elf() (src/native/CMakeLists.txt); a macOS host has none.
# LIB: png jpeg tiff gif FreeType harfbuzz, default all (tiff needs jpeg). Writes OUT/ARCH/{lib,include,obj} and OUT/{dl,src}, nothing else;
# nothing that it builds is run, and nothing of the host's SDK is read.
# Inputs, all required, none of them built here:
#   LIBSYSTEM     directory with libSystem.tbd for ARCH (what fwbuild.py takes as --libsystem)
#   LIBZ          the guest's libz.1.dylib or a .tbd of it
#   LIBC_INCLUDE  C header directories, separated by colons, first match wins (fwbuild.py: --libc-include); they include zlib.h
#   CXX_INCLUDE   libc++ header directories (with __config_site), separated by colons; for harfbuzz only
# Optional: DL (the download directory, default OUT/dl), JOBS (default 3).
set -euo pipefail
export ZERO_AR_DATE=1 # no times in the output: the same input gives the same bytes
HERE="$(cd "$(dirname "$0")" && pwd)"
ARCH="${1:?usage: build.sh ARCH OUT [LIB...]}"
OUT_ARG="${2:?usage: build.sh ARCH OUT [LIB...]}"
shift 2
case "$ARCH" in arm64 | x86_64) ;; *) echo "FAIL: no recipe for $ARCH: arm64 and x86_64 only" >&2; exit 2 ;; esac
[ -f "${LIBSYSTEM:?}/libSystem.tbd" ] || { echo "FAIL: $LIBSYSTEM has no libSystem.tbd" >&2; exit 2; }
[ -f "${LIBZ:?}" ] || { echo "FAIL: $LIBZ is missing" >&2; exit 2; }
[ $# -gt 0 ] || set -- png jpeg tiff gif FreeType harfbuzz
seen_jpeg=0; need_cxx=0
for n; do
	case "$n" in
	png | gif | FreeType) ;;
	jpeg) seen_jpeg=1 ;;
	tiff) [ "$seen_jpeg" = 1 ] || [ -f "$OUT_ARG/$ARCH/lib/libjpeg.dylib" ] || { echo "FAIL: tiff needs jpeg, build that first" >&2; exit 2; } ;;
	harfbuzz) need_cxx=1 ;;
	*) echo "FAIL: unknown library $n" >&2; exit 2 ;;
	esac
done

dirs() { # dirs LIST: -isystem for each directory of a list with colons (no globbing)
	local d IFS=:
	set -f
	for d in $1; do [ -d "$d" ] || { set +f; echo "FAIL: no directory $d" >&2; return 1; }; printf '%s\n' "-isystem" "$d"; done
	set +f
}
lines() { CDIRS=(); while IFS= read -r d; do CDIRS+=("$d"); done <<< "$1"; }
d="$(dirs "${LIBC_INCLUDE:?}")"; lines "$d"
if [ "$need_cxx" = 1 ]; then CXX_D="$(dirs "${CXX_INCLUDE:?}")"; fi

mkdir -p "$OUT_ARG"
TOP="$(cd "$OUT_ARG" && pwd -P)"
PINS="$HERE/pins.tsv" "$HERE/../host_prefix/fetch.sh" "${DL:-$TOP/dl}" "$TOP/src"
SRC="$TOP/src"; OUT="$TOP/$ARCH"; L="$OUT/lib"; I="$OUT/include"
mkdir -p "$L" "$I" "$OUT/obj/nosdk"
version() { awk -F'\t' -v n="$1" '$1 == n { print $2 }' "$HERE/pins.tsv"; }
genhdr() { python3 -I "$HERE/../host_prefix/genhdr.py" "$@"; }
MIN=(-arch "$ARCH" -mmacosx-version-min=11.0)
# -isysroot: an empty directory, so that neither clang nor ld falls back to the host's SDK
CC=("${MIN[@]}" -O2 -w -nostdinc -isysroot "$OUT/obj/nosdk" -D_FORTIFY_SOURCE=0 -D_DARWIN_C_SOURCE)
SYS=("${CDIRS[@]}" -isystem "$(clang -print-resource-dir)/include")

cc() { # cc NAME ARGS...: one object of library $n
	local o="$OUT/obj/$n/$1.o"; shift
	clang "${CC[@]}" "${SYS[@]}" "$@" -o "$o"
	OBJ+=("$o")
}
link() { # link PIN ARGS...: lib$n.dylib, with the install name and the compatibility version of the wrap_elf() library and the package's own version
	local v f="$L/lib$n.dylib"
	v="$(version "$1")"; shift
	clang "${MIN[@]}" -dynamiclib -nostdlib -isysroot "$OUT/obj/nosdk" -Wl,-no_fixup_chains -Wl,-not_for_dyld_shared_cache -Wl,-dead_strip_dylibs \
		-install_name "/usr/lib/native/lib$n.dylib" -compatibility_version 1.0.0 -current_version "$v" -L"$LIBSYSTEM" -lSystem "$@" -o "$f.new" || { rm -f "$f.new"; return 1; }
	codesign -s - -f -i "lib$n" "$f.new" || { rm -f "$f.new"; return 1; }
	mv "$f.new" "$f"
}

for n; do
	OBJ=(); rm -rf "${OUT:?}/obj/$n"; mkdir -p "$OUT/obj/$n"
	case "$n" in
	png) # the default configuration that the release ships; NEON code on arm64, plain C on x86_64 (PNG_INTEL_SSE is off by default)
		S="$SRC/libpng"
		cp "$S/png.h" "$S/pngconf.h" "$I/"; cp "$S/scripts/pnglibconf.h.prebuilt" "$I/pnglibconf.h"
		F=(png pngerror pngget pngmem pngpread pngread pngrio pngrtran pngrutil pngset pngtrans pngwio pngwrite pngwtran pngwutil)
		case "$ARCH" in arm64) F+=(arm/arm_init arm/filter_neon_intrinsics arm/palette_neon_intrinsics) ;; esac
		for f in "${F[@]}"; do cc "${f##*/}" -I"$I" -I"$S" -c "$S/$f.c"; done
		link libpng "$LIBZ" "${OBJ[@]}"
		;;
	jpeg) # the package's CMake files, as a cross build (a system name is given, and probes only compile): CMake starts nothing that it built.
		# libjpeg 8 interface, as Ubuntu builds it, so that frameworks compiled there fit. C code only: no nasm needed.
		S="$SRC/libjpeg-turbo"; J="$OUT/obj/jpeg/build"
		cflags=""
		for w in "${CC[@]}" "${SYS[@]}"; do
			case "$w" in *'$'* | *'`'* | *'\'* | *'"'*) echo "FAIL: unsupported shell metacharacter in jpeg C flags: $w" >&2; exit 2 ;; esac
			cflags+="\"$w\" "
		done
		cmake -S "$S" -B "$J" -DCMAKE_SYSTEM_NAME=Darwin -DCMAKE_SYSTEM_PROCESSOR="$ARCH" -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
			-DCMAKE_C_COMPILER=clang -DCMAKE_OSX_ARCHITECTURES="$ARCH" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 -DCMAKE_OSX_SYSROOT="$OUT/obj/nosdk" \
			-DCMAKE_BUILD_TYPE=None -DENABLE_SHARED=0 -DENABLE_STATIC=1 -DWITH_JPEG8=1 -DWITH_SIMD=0 -DWITH_TURBOJPEG=0 -DWITH_TOOLS=0 -DWITH_TESTS=0 \
			"-DCMAKE_C_FLAGS=$cflags" > "$J.log" 2>&1 || { tail -20 "$J.log" >&2; exit 1; }
		cmake --build "$J" --target jpeg-static -j "${JOBS:-3}" >> "$J.log" 2>&1 || { tail -20 "$J.log" >&2; exit 1; }
		cp "$S/src/jpeglib.h" "$S/src/jmorecfg.h" "$S/src/jerror.h" "$J/jconfig.h" "$I/"
		link libjpeg-turbo -Wl,-force_load,"$J/libjpeg.a"
		;;
	tiff) # zlib and JPEG; no JBIG, LERC, LZMA, WebP or Zstandard. No mmap: Onyx2D reads from memory
		S="$SRC/tiff/libtiff"
		[ -f "$L/libjpeg.dylib" ] || { echo "FAIL: tiff needs jpeg, build that first" >&2; exit 1; }
		cp "$S/tiff.h" "$S/tiffio.h" "$S/tiffvers.h" "$I/"
		C=(CCITT_SUPPORT=1 CHECK_JPEG_YCBCR_SUBSAMPLING=1)
		genhdr "$S/tiffconf.h.cmake.in" "$I/tiffconf.h" TIFF_{INT,UINT}{8,16,32,64}_T= TIFF_SSIZE_T=int64_t HOST_BIG_ENDIAN=0 HAVE_IEEEFP=1 \
			"${C[@]}" {JPEG,LOGLUV,LZW,NEXT,OJPEG,PACKBITS,PIXARLOG,THUNDER,ZIP,SUBIFD,MDI}_SUPPORT=1 {JBIG,LERC,LIBDEFLATE}_SUPPORT=0 \
			STRIPCHOP_DEFAULT=1 DEFAULT_EXTRASAMPLE_AS_ALPHA=1
		# genhdr.py has no rule for #cmakedefine01, which is "#define NAME 0" or "1"
		sed -E 's/^#cmakedefine01[[:space:]]+([A-Za-z_][A-Za-z0-9_]*).*$/#define \1 @\1@/' "$S/tif_config.h.cmake.in" > "$OUT/obj/tiff/tif_config.h.in"
		genhdr "$OUT/obj/tiff/tif_config.h.in" "$OUT/obj/tiff/tif_config.h" "${C[@]}" {CHUNKY_STRIP_READ,CXX,LERC,LZMA,WEBP,ZSTD}_SUPPORT=0 DEFER_STRILE_LOAD=0 \
			HAVE_{ASSERT_H,FCNTL_H,FSEEKO,STRINGS_H,SYS_TYPES_H,UNISTD_H,JPEGTURBO_DUAL_MODE_8_12}=1 \
			HAVE_{DECL_OPTARG,GETOPT,GLUT_GLUT_H,GL_GLUT_H,GL_GLU_H,GL_GL_H,IO_H,JBG_NEWLEN,MMAP,OPENGL_GLU_H,OPENGL_GL_H,SETMODE}=0 \
			JPEG_DUAL_MODE_8_12=0 LERC_STATIC=0 LIBJPEG_12_PATH= PACKAGE_NAME=tiff PACKAGE_BUGREPORT= PACKAGE_TARNAME=tiff PACKAGE_URL= \
			SIZEOF_SIZE_T=8 STRIP_SIZE_DEFAULT=8192 TIFF_MAX_DIR_COUNT=1048576 USE_WIN32_FILEIO=0 WORDS_BIGENDIAN=0
		for f in "$S"/tif_*.c; do
			f="${f##*/}"; [ "$f" = tif_win32.c ] || cc "${f%.c}" -I"$OUT/obj/tiff" -I"$I" -I"$S" -c "$S/$f"
		done
		link tiff "$LIBZ" "$L/libjpeg.dylib" "${OBJ[@]}"
		;;
	gif)
		S="$SRC/giflib"
		cp "$S/gif_lib.h" "$I/"
		for f in dgif_lib egif_lib gifalloc gif_err gif_hash gif_font quantize openbsd-reallocarray; do cc "$f" -I"$S" -c "$S/$f.c"; done
		link giflib "${OBJ[@]}"
		;;
	FreeType) # every module of the default build but hvf, which needs a library of Apple; its own copy of zlib's inflate
		S="$SRC/freetype"
		rm -rf "$I/freetype2"; mkdir -p "$I/freetype2"; cp -R "$S/include/ft2build.h" "$S/include/freetype" "$I/freetype2/"
		sed '/hvf/d' "$S/include/freetype/config/ftmodule.h" > "$I/freetype2/freetype/config/ftmodule.h"
		for f in autofit/autofit base/ft{base,init,system,debug,bbox,bitmap,cid,fstype,gasp,glyph,gxval,mm,otval,patent,pfr,stroke,synth,type1,winfnt,bdf} \
			bdf/bdf bzip2/ftbzip2 cache/ftcache cff/cff cid/type1cid gzip/ftgzip lzw/ftlzw pcf/pcf pfr/pfr psaux/psaux pshinter/pshinter psnames/psnames \
			raster/raster sdf/sdf sfnt/sfnt smooth/smooth svg/svg truetype/truetype type1/type1 type42/type42 winfonts/winfnt; do
			cc "${f//\//_}" -DFT2_BUILD_LIBRARY -I"$I/freetype2" -c "$S/src/$f.c"
		done
		link freetype "${OBJ[@]}"
		;;
	harfbuzz) # an object that CoreText links in, hidden, so that it cannot clash with an application's own; definitions and options are those of
		# Darling's external/harfbuzz/darling/CMakeLists.txt
		S="$SRC/harfbuzz/src"
		rm -rf "$I/harfbuzz"; mkdir -p "$I/harfbuzz"; cp "$S"/hb*.h "$I/harfbuzz/"
		lines "$CXX_D"
		clang++ "${CC[@]}" -std=gnu++14 -nostdinc++ -fno-exceptions -fno-rtti -fno-threadsafe-statics -fvisibility=hidden -fvisibility-inlines-hidden \
			-DHAVE_PTHREAD=1 -DHB_NO_GETENV -DHB_NO_SETLOCALE "${CDIRS[@]}" "${SYS[@]}" -I"$S" -c "$S/harfbuzz.cc" -o "$L/harfbuzz.o.new" || { rm -f "$L/harfbuzz.o.new"; exit 1; }
		mv "$L/harfbuzz.o.new" "$L/harfbuzz.o"
		echo "harfbuzz.o $ARCH $(shasum -a 256 "$L/harfbuzz.o" | cut -c1-12)"
		continue
		;;
	*) echo "FAIL: unknown library $n" >&2; exit 2 ;;
	esac
	echo "lib$n.dylib $ARCH $(shasum -a 256 "$L/lib$n.dylib" | cut -c1-12)"
done

#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# install_headers.sh SRC_DIR PREFIX: copies the public headers of the extracted archives (fetch.sh) into PREFIX/include in the
# layout of a Linux development package, and generates the headers the default upstream build generates (genhdr.py). The
# values below are the upstream defaults for a 64-bit little-endian Unix: zlib and libjpeg for libtiff, no JBIG, LERC or libdeflate.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$1"; P="$2"
GEN="python3 -I $HERE/genhdr.py"
I="$P/include"
mkdir -p "$I"

# libpng: pnglibconf.h is the prebuilt one the release ships (the default configuration)
mkdir -p "$I/libpng16"
cp "$SRC/libpng/png.h" "$SRC/libpng/pngconf.h" "$I/libpng16/"
cp "$SRC/libpng/scripts/pnglibconf.h.prebuilt" "$I/libpng16/pnglibconf.h"
for h in png.h pngconf.h pnglibconf.h; do ln -sf libpng16/$h "$I/$h"; done

# FreeType: ftoption.h and ftmodule.h as shipped (the default build)
mkdir -p "$I/freetype2"
cp "$SRC/freetype/include/ft2build.h" "$I/freetype2/"
cp -R "$SRC/freetype/include/freetype" "$I/freetype2/"

mkdir -p "$I/fontconfig"
cp "$SRC/fontconfig/fontconfig/fontconfig.h" "$SRC/fontconfig/fontconfig/fcfreetype.h" "$SRC/fontconfig/fontconfig/fcprivate.h" "$I/fontconfig/"

# libjpeg-turbo: the default build emulates libjpeg 6.2, with arithmetic coding and SIMD
cp "$SRC/libjpeg-turbo/jpeglib.h" "$SRC/libjpeg-turbo/jmorecfg.h" "$SRC/libjpeg-turbo/jerror.h" "$SRC/libjpeg-turbo/turbojpeg.h" "$I/"
$GEN "$SRC/libjpeg-turbo/jconfig.h.in" "$I/jconfig.h" JPEG_LIB_VERSION=62 VERSION=3.0.4 LIBJPEG_TURBO_VERSION_NUMBER=3000004 \
	C_ARITH_CODING_SUPPORTED=1 D_ARITH_CODING_SUPPORTED=1 WITH_SIMD=1 RIGHT_SHIFT_IS_UNSIGNED=0

# libtiff: tiffvers.h ships generated
cp "$SRC/tiff/libtiff/tiff.h" "$SRC/tiff/libtiff/tiffio.h" "$SRC/tiff/libtiff/tiffvers.h" "$I/"
$GEN "$SRC/tiff/libtiff/tiffconf.h.cmake.in" "$I/tiffconf.h" TIFF_INT8_T=int8_t TIFF_UINT8_T=uint8_t TIFF_INT16_T=int16_t \
	TIFF_UINT16_T=uint16_t TIFF_INT32_T=int32_t TIFF_UINT32_T=uint32_t TIFF_INT64_T=int64_t TIFF_UINT64_T=uint64_t \
	TIFF_SSIZE_T=int64_t HOST_BIG_ENDIAN=0 HAVE_IEEEFP=1 CCITT_SUPPORT=1 JPEG_SUPPORT=1 JBIG_SUPPORT=0 LERC_SUPPORT=0 \
	LOGLUV_SUPPORT=1 LZW_SUPPORT=1 NEXT_SUPPORT=1 OJPEG_SUPPORT=1 PACKBITS_SUPPORT=1 PIXARLOG_SUPPORT=1 THUNDER_SUPPORT=1 \
	ZIP_SUPPORT=1 LIBDEFLATE_SUPPORT=0 STRIPCHOP_DEFAULT=1 SUBIFD_SUPPORT=1 DEFAULT_EXTRASAMPLE_AS_ALPHA=1 \
	CHECK_JPEG_YCBCR_SUBSAMPLING=1 MDI_SUPPORT=1

cp "$SRC/giflib/gif_lib.h" "$I/"

# D-Bus: the public headers, and dbus-arch-deps.h in the arch directory, as dbus-1.pc says
mkdir -p "$I/dbus-1.0/dbus" "$P/lib/dbus-1.0/include/dbus"
for h in dbus dbus-address dbus-bus dbus-connection dbus-errors dbus-macros dbus-memory dbus-message dbus-misc dbus-pending-call \
	dbus-protocol dbus-server dbus-shared dbus-signature dbus-syntax dbus-threads dbus-types; do
	cp "$SRC/dbus/dbus/$h.h" "$I/dbus-1.0/dbus/"
done
$GEN "$SRC/dbus/dbus/dbus-arch-deps.h.in" "$P/lib/dbus-1.0/include/dbus/dbus-arch-deps.h" DBUS_INT64_TYPE=long \
	DBUS_INT64_MODIFIER=l 'DBUS_INT64_CONSTANT=(val##L)' 'DBUS_UINT64_CONSTANT=(val##UL)' DBUS_INT32_TYPE=int DBUS_INT16_TYPE=short \
	DBUS_SIZEOF_VOID_P=8 DBUS_MAJOR_VERSION=1 DBUS_MINOR_VERSION=16 DBUS_MICRO_VERSION=2 DBUS_VERSION=1.16.2

# zlib: zconf.h as ./configure leaves it (unistd.h is there)
cp "$SRC/zlib/zlib.h" "$I/"
sed 's|^#ifdef HAVE_UNISTD_H .*|#if 1|' "$SRC/zlib/zconf.h.in" > "$I/zconf.h"

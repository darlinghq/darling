# SPDX-License-Identifier: GPL-3.0-or-later
project(AppleJPEGXL)

# AppleJPEGXL exports the public API of libjxl (PROVENANCE.md). Upstream builds three libraries (jxl, jxl_cms,
# jxl_threads); macOS has one. The source lists are upstream's own lib/jxl_lists.cmake.
set(JXL_DIR ${CMAKE_SOURCE_DIR}/src/external/libjxl)
set(HWY_DIR ${CMAKE_SOURCE_DIR}/src/external/highway)
set(SKCMS_DIR ${CMAKE_SOURCE_DIR}/src/external/skcms)
set(BROTLI_DIR ${CMAKE_SOURCE_DIR}/src/external/brotli/c)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

include(${JXL_DIR}/lib/jxl_lists.cmake)
set(jxl_sources
	${JPEGXL_INTERNAL_DEC_SOURCES} ${JPEGXL_INTERNAL_DEC_BOX_SOURCES} ${JPEGXL_INTERNAL_DEC_JPEG_SOURCES}
	${JPEGXL_INTERNAL_ENC_SOURCES} ${JPEGXL_INTERNAL_CMS_SOURCES} ${JPEGXL_INTERNAL_THREADS_SOURCES})
list(FILTER jxl_sources INCLUDE REGEX "\\.cc$")
list(REMOVE_DUPLICATES jxl_sources)
list(TRANSFORM jxl_sources PREPEND ${JXL_DIR}/lib/)

set(hwy_sources abort.cc aligned_allocator.cc per_target.cc print.cc targets.cc)
list(TRANSFORM hwy_sources PREPEND ${HWY_DIR}/hwy/)

# AppleJPEGXL.tbd in Xcode's SDK lists x86_64, arm64 and arm64e, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

# skcms without its AVX2 and AVX-512 files: their per-file -march flags cannot be given to a fat compile.
set(skcms_sources ${SKCMS_DIR}/skcms.cc ${SKCMS_DIR}/src/skcms_TransformBaseline.cc)

file(GLOB brotli_sources ${BROTLI_DIR}/common/*.c ${BROTLI_DIR}/dec/*.c ${BROTLI_DIR}/enc/*.c)

include_directories(
	${CMAKE_CURRENT_SOURCE_DIR}/include
	${JXL_DIR}
	${JXL_DIR}/lib/include
	${HWY_DIR}
	${SKCMS_DIR}
	${BROTLI_DIR}
	${BROTLI_DIR}/include
)

# Transcoding and boxes on, skcms, no AVX-512 and no SVE.
add_definitions(
	-DJXL_INTERNAL_LIBRARY_BUILD -DJXL_CMS_INTERNAL_LIBRARY_BUILD -DJXL_THREADS_INTERNAL_LIBRARY_BUILD
	-DJPEGXL_ENABLE_TRANSCODE_JPEG=1 -DJPEGXL_ENABLE_BOXES=1 -DJPEGXL_ENABLE_SKCMS=1 -DFJXL_ENABLE_AVX512=0
	-DSKCMS_DISABLE_HSW -DSKCMS_DISABLE_SKX
	"-DHWY_DISABLED_TARGETS=(HWY_SSSE3|HWY_AVX3|HWY_AVX3_SPR|HWY_AVX3_ZEN4|HWY_SVE|HWY_SVE2|HWY_SVE_256|HWY_SVE2_128|HWY_RVV)"
)

# Darling strips -DNDEBUG from every build type; without it libjxl is a debug build whose checks trap.
set_source_files_properties(${jxl_sources} ${hwy_sources} ${skcms_sources} PROPERTIES
	COMPILE_FLAGS "-std=c++17 -fno-rtti -fno-exceptions -fvisibility=hidden -O2 -DNDEBUG -Wno-vla-cxx-extension")
set_source_files_properties(${brotli_sources} PROPERTIES COMPILE_FLAGS "-O2")

add_framework(AppleJPEGXL
	CURRENT_VERSION
	PRIVATE
	VERSION A

	SOURCES
		${jxl_sources}
		${hwy_sources}
		${skcms_sources}
		${brotli_sources}

	LINK_FLAGS
		"-Wl,-exported_symbols_list,${CMAKE_CURRENT_SOURCE_DIR}/AppleJPEGXL.exp"

	DEPENDENCIES
		system
		cxx
)

install(FILES ${JXL_DIR}/LICENSE ${JXL_DIR}/PATENTS
	DESTINATION libexec/darling/usr/share/licenses/libjxl)
install(FILES ${BROTLI_DIR}/../LICENSE DESTINATION libexec/darling/usr/share/licenses/brotli)
install(FILES ${HWY_DIR}/LICENSE-BSD3 DESTINATION libexec/darling/usr/share/licenses/highway)
install(FILES ${SKCMS_DIR}/LICENSE DESTINATION libexec/darling/usr/share/licenses/skcms)

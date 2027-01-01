project(ate)

# /usr/lib/libate.dylib, the texture block encoder and decoder. ASTC is compressed with Arm's astc-encoder
# (src/external/astc-encoder, Apache-2.0), built into the library, and decompressed with the decoder of
# src/libtexturecodec. The baseline instruction set is that of each slice (SSE2 and later features the compiler
# enables by default on x86, NEON on arm64); no extra ISA flags. There is no ppc slice.

set(DYLIB_INSTALL_NAME "/usr/lib/libate.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "3.0.9")

set(ASTCENC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../external/astc-encoder/Source)
set(ASTCENC_SOURCES
	${ASTCENC_DIR}/astcenc_averages_and_directions.cpp
	${ASTCENC_DIR}/astcenc_block_sizes.cpp
	${ASTCENC_DIR}/astcenc_color_quantize.cpp
	${ASTCENC_DIR}/astcenc_color_unquantize.cpp
	${ASTCENC_DIR}/astcenc_compress_symbolic.cpp
	${ASTCENC_DIR}/astcenc_compute_variance.cpp
	${ASTCENC_DIR}/astcenc_decompress_symbolic.cpp
	${ASTCENC_DIR}/astcenc_diagnostic_trace.cpp
	${ASTCENC_DIR}/astcenc_entry.cpp
	${ASTCENC_DIR}/astcenc_find_best_partitioning.cpp
	${ASTCENC_DIR}/astcenc_ideal_endpoints_and_weights.cpp
	${ASTCENC_DIR}/astcenc_image.cpp
	${ASTCENC_DIR}/astcenc_integer_sequence.cpp
	${ASTCENC_DIR}/astcenc_mathlib.cpp
	${ASTCENC_DIR}/astcenc_mathlib_softfloat.cpp
	${ASTCENC_DIR}/astcenc_partition_tables.cpp
	${ASTCENC_DIR}/astcenc_percentile_tables.cpp
	${ASTCENC_DIR}/astcenc_pick_best_endpoint_format.cpp
	${ASTCENC_DIR}/astcenc_quantization.cpp
	${ASTCENC_DIR}/astcenc_symbolic_physical.cpp
	${ASTCENC_DIR}/astcenc_weight_align.cpp
	${ASTCENC_DIR}/astcenc_weight_quant_xfer_tables.cpp
)

add_darling_library(ate
	src/ate_codec.cpp
	src/libate.mm
	${ASTCENC_SOURCES}
)
target_include_directories(ate PRIVATE include ${ASTCENC_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../libtexturecodec/include)
target_compile_options(ate PRIVATE -std=c++17 -fvisibility-inlines-hidden)
# astc-encoder is built for reproducible results, without fused multiply-add
set_source_files_properties(${ASTCENC_SOURCES} PROPERTIES COMPILE_FLAGS "-ffp-contract=off -fvisibility=hidden -DNDEBUG")
make_fat(ate)
# only the public API is exported
set_property(TARGET ate APPEND_STRING PROPERTY LINK_FLAGS " -Wl,-exported_symbols_list,${CMAKE_CURRENT_SOURCE_DIR}/exported_symbols.txt")
set_property(TARGET ate APPEND PROPERTY LINK_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/exported_symbols.txt)
target_link_libraries(ate system objc cxx darling_texturecodec)

install(TARGETS ate DESTINATION libexec/darling/usr/lib)

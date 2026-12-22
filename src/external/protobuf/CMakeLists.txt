project(protobuf)

cmake_minimum_required(VERSION 3.13)

# Upstream protocolbuffers/protobuf v2.5.0 (BSD-3-Clause), expected as the submodule
# src/external/protobuf/protobuf (fork: cristim/darling-protobuf).
# The two libraries replace the ones shipped with the private WirelessDiagnostics framework.
# Their C++ symbols live in namespace wireless_diagnostics::google::protobuf, so the build
# renames the top-level `google` namespace with a macro (C++17 nested namespace definitions
# make `namespace google {` legal as `namespace wireless_diagnostics::google {`).
# DARLING: v2.5.0 predates arm64; the submodule pins the fork's `darling` branch (tag
# darling-v2.5.0-1), which adds an aarch64 branch to stubs/platform_macros.h on top of v2.5.0.

set(PB protobuf/src/google/protobuf)

set(protobuf_lite_sources
	${PB}/stubs/atomicops_internals_x86_gcc.cc
	${PB}/stubs/common.cc
	${PB}/stubs/once.cc
	${PB}/stubs/stringprintf.cc
	${PB}/extension_set.cc
	${PB}/generated_message_util.cc
	${PB}/message_lite.cc
	${PB}/repeated_field.cc
	${PB}/wire_format_lite.cc
	${PB}/io/coded_stream.cc
	${PB}/io/zero_copy_stream.cc
	${PB}/io/zero_copy_stream_impl_lite.cc
	# The lite library also exports FileInputStream, IstreamInputStream and friends, which
	# upstream keeps in zero_copy_stream_impl.cc.
	${PB}/io/zero_copy_stream_impl.cc
)

# Upstream libprotobuf minus its lite sources, minus gzip_stream, compiler/importer and
# compiler/parser (none of their names are exported by the library being replaced).
set(protobuf_full_sources
	${PB}/stubs/strutil.cc
	${PB}/stubs/substitute.cc
	${PB}/stubs/structurally_valid.cc
	${PB}/descriptor.cc
	${PB}/descriptor.pb.cc
	${PB}/descriptor_database.cc
	${PB}/dynamic_message.cc
	${PB}/extension_set_heavy.cc
	${PB}/generated_message_reflection.cc
	${PB}/message.cc
	${PB}/reflection_ops.cc
	${PB}/service.cc
	${PB}/text_format.cc
	${PB}/unknown_field_set.cc
	${PB}/wire_format.cc
	${PB}/io/printer.cc
	${PB}/io/tokenizer.cc
)

set(protobuf_install_dir libexec/darling/System/Library/PrivateFrameworks/WirelessDiagnostics.framework/Versions/A/Libraries)
set(protobuf_install_prefix /System/Library/PrivateFrameworks/WirelessDiagnostics.framework/Versions/A/Libraries)

set(protobuf_flags "-O2 -w -fPIC -std=gnu++17 -DHAVE_CONFIG_H -Dgoogle=wireless_diagnostics::google")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${protobuf_flags}")

# Upstream includes "config.h" (HAVE_CONFIG_H); provide the hand-written one under that name.
configure_file(protobuf-config.h ${CMAKE_CURRENT_BINARY_DIR}/config/config.h COPYONLY)
include_directories(
	${CMAKE_CURRENT_SOURCE_DIR}/protobuf/src
	${CMAKE_CURRENT_BINARY_DIR}/config
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(DYLIB_INSTALL_NAME "${protobuf_install_prefix}/libprotobuf-lite.dylib")
add_darling_library(protobuf-lite SHARED ${protobuf_lite_sources})
make_fat(protobuf-lite)
target_link_libraries(protobuf-lite system cxx)
# Export exactly the names of the library being replaced (also guards against template-instantiation drift).
# The list holds the spelling of the i386 and arm64 slices; there va_list is `char *` (mangled `Pc`), while
# x86_64's is `__va_list_tag[1]` (mangled `P13__va_list_tag`), so StringAppendV has another name in that slice.
# ld64 fails on a listed symbol a slice lacks, so the x86_64 slice gets a list with that name rewritten.
file(READ ${CMAKE_CURRENT_SOURCE_DIR}/tests/libprotobuf-lite.exports protobuf_lite_exports)
string(REPLACE "13StringAppendVEPNSt3__112basic_stringIcNS2_11char_traitsIcEENS2_9allocatorIcEEEEPKcPc"
	"13StringAppendVEPNSt3__112basic_stringIcNS2_11char_traitsIcEENS2_9allocatorIcEEEEPKcP13__va_list_tag"
	protobuf_lite_exports_x86_64 "${protobuf_lite_exports}")
if (protobuf_lite_exports_x86_64 STREQUAL protobuf_lite_exports)
	message(FATAL_ERROR "tests/libprotobuf-lite.exports has no StringAppendV with a char * va_list to respell for x86_64")
endif()
file(GENERATE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/libprotobuf-lite-x86_64.exports CONTENT "${protobuf_lite_exports_x86_64}")
target_link_options(protobuf-lite PRIVATE
	"SHELL:-Xarch_i386 -Wl,-exported_symbols_list,${CMAKE_CURRENT_SOURCE_DIR}/tests/libprotobuf-lite.exports"
	"SHELL:-Xarch_arm64 -Wl,-exported_symbols_list,${CMAKE_CURRENT_SOURCE_DIR}/tests/libprotobuf-lite.exports"
	"SHELL:-Xarch_x86_64 -Wl,-exported_symbols_list,${CMAKE_CURRENT_BINARY_DIR}/libprotobuf-lite-x86_64.exports")
set_property(TARGET protobuf-lite APPEND PROPERTY LINK_DEPENDS
	${CMAKE_CURRENT_SOURCE_DIR}/tests/libprotobuf-lite.exports)
set_target_properties(protobuf-lite PROPERTIES OUTPUT_NAME "protobuf-lite")

set(DYLIB_INSTALL_NAME "${protobuf_install_prefix}/libprotobuf.dylib")
add_darling_library(protobuf SHARED ${protobuf_full_sources})
make_fat(protobuf)
target_link_libraries(protobuf system cxx protobuf-lite)
target_link_options(protobuf PRIVATE -Wl,-exported_symbols_list,${CMAKE_CURRENT_SOURCE_DIR}/tests/libprotobuf.exports)
set_target_properties(protobuf PROPERTIES OUTPUT_NAME "protobuf")
reexport(protobuf protobuf-lite ${CMAKE_CURRENT_BINARY_DIR}/libprotobuf-lite.dylib)

install(TARGETS protobuf-lite protobuf DESTINATION ${protobuf_install_dir})

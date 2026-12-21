project(protobuf)

cmake_minimum_required(VERSION 3.13)

# Upstream protocolbuffers/protobuf v2.5.0 (BSD-3-Clause), expected as the submodule
# src/external/protobuf/protobuf (fork: cristim/darling-protobuf).
# The two libraries replace the ones shipped with the private WirelessDiagnostics framework.
# Their C++ symbols live in namespace wireless_diagnostics::google::protobuf, so the build
# renames the top-level `google` namespace with a macro (C++17 nested namespace definitions
# make `namespace google {` legal as `namespace wireless_diagnostics::google {`).
# DARLING: v2.5.0 predates arm64, so patches/0001-platform-macros-aarch64.patch adds an
# aarch64 branch to stubs/platform_macros.h (the Darwin atomics then apply unchanged). The
# submodule stays at the upstream tag; the patch is applied in the source tree at configure
# time and a patch that does not apply is a configuration error.

set(PB protobuf/src/google/protobuf)

set(protobuf_patch ${CMAKE_CURRENT_SOURCE_DIR}/patches/0001-platform-macros-aarch64.patch)
find_program(PATCH_EXECUTABLE patch REQUIRED)
# Already applied (reverse applies cleanly): nothing to do.
execute_process(COMMAND ${PATCH_EXECUTABLE} -p1 -R --dry-run -i ${protobuf_patch}
	WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/protobuf
	RESULT_VARIABLE protobuf_patch_applied OUTPUT_QUIET ERROR_QUIET)
if(NOT protobuf_patch_applied EQUAL 0)
	execute_process(COMMAND ${PATCH_EXECUTABLE} -p1 -i ${protobuf_patch}
		WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/protobuf
		RESULT_VARIABLE protobuf_patch_rc OUTPUT_VARIABLE protobuf_patch_out ERROR_VARIABLE protobuf_patch_out)
	if(NOT protobuf_patch_rc EQUAL 0)
		message(FATAL_ERROR "protobuf: ${protobuf_patch} does not apply to the v2.5.0 submodule:\n${protobuf_patch_out}")
	endif()
endif()

set(protobuf_lite_sources
	${PB}/stubs/atomicops_internals_x86_gcc.cc
	${PB}/stubs/atomicops_internals_x86_msvc.cc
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
set_target_properties(protobuf-lite PROPERTIES OUTPUT_NAME "protobuf-lite")

set(DYLIB_INSTALL_NAME "${protobuf_install_prefix}/libprotobuf.dylib")
add_darling_library(protobuf SHARED ${protobuf_full_sources})
make_fat(protobuf)
target_link_libraries(protobuf system cxx protobuf-lite)
set_target_properties(protobuf PROPERTIES OUTPUT_NAME "protobuf")
reexport(protobuf protobuf-lite ${CMAKE_CURRENT_BINARY_DIR}/libprotobuf-lite.dylib)

install(TARGETS protobuf-lite protobuf DESTINATION ${protobuf_install_dir})

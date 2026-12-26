# In whole-module mode, _darling_swift_compile calls `swiftc -frontend`, which only emits
# `<Module>.abi.json` when passed `-emit-abi-descriptor-path` explicitly.
#
# Needs cmake and ninja, no Swift toolchain (a stand-in compiler checks the arguments and writes outputs):
#   cmake -P tests/cmake/swift-wmo-abi-descriptor.cmake [-DSCRATCH_DIR=<empty dir for the scratch build>]
get_filename_component(root "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
if (NOT SCRATCH_DIR)
	if (DEFINED ENV{TMPDIR} AND NOT "$ENV{TMPDIR}" STREQUAL "")
		set(SCRATCH_DIR "$ENV{TMPDIR}/darling-swift-wmo-abi-descriptor-test")
	else()
		set(SCRATCH_DIR "/tmp/darling-swift-wmo-abi-descriptor-test")
	endif()
endif()
get_filename_component(SCRATCH_DIR "${SCRATCH_DIR}" ABSOLUTE)
find_program(ninja ninja)
if (NOT ninja)
	message(FATAL_ERROR "ninja is needed")
endif()
if (EXISTS "${SCRATCH_DIR}")
	message(FATAL_ERROR "${SCRATCH_DIR} exists; pass an empty -DSCRATCH_DIR or remove it")
endif()
set(src "${SCRATCH_DIR}/src")
set(bin "${SCRATCH_DIR}/build")
file(MAKE_DIRECTORY "${src}")
file(WRITE "${src}/a file.swift" "// a\n")

# Stand-in for swiftc -frontend: records argv and creates requested outputs.
file(WRITE "${src}/fake-swiftc" [=[#!/bin/sh
set -eu
out=""
module=""
abi=""
deps=""
frontend=0
if [ "${1:-}" = "-frontend" ]; then
	frontend=1
fi
args_log="${FAKE_SWIFTC_LOG:-}"
if [ -n "$args_log" ]; then
	printf '%s\n' "$@" > "$args_log"
fi
while [ $# -gt 0 ]; do
	case "$1" in
	-o) out="$2"; shift ;;
	-emit-module-path) module="$2"; shift ;;
	-emit-abi-descriptor-path) abi="$2"; shift ;;
	-emit-dependencies-path) deps="$2"; shift ;;
	esac
	shift
done
[ "$frontend" -eq 1 ] || { echo "expected -frontend" >&2; exit 2; }
if [ -n "$out" ]; then mkdir -p "$(dirname "$out")"; : > "$out"; fi
if [ -n "$module" ]; then mkdir -p "$(dirname "$module")"; : > "$module"; fi
if [ -n "$abi" ]; then mkdir -p "$(dirname "$abi")"; : > "$abi"; fi
if [ -n "$deps" ]; then mkdir -p "$(dirname "$deps")"; : > "$deps"; fi
]=])
file(CHMOD "${src}/fake-swiftc" PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)

file(WRITE "${src}/CMakeLists.txt" [=[
cmake_minimum_required(VERSION 3.15)
project(swift_wmo_abi_descriptor_test NONE)
list(APPEND CMAKE_MODULE_PATH "${DARLING_ROOT}/cmake")
include(darling_swift)
set(SWIFT_COMPILER "${CMAKE_CURRENT_SOURCE_DIR}/fake-swiftc")
set(SWIFT_TOOLCHAIN_USR "${CMAKE_CURRENT_BINARY_DIR}/toolchain")

_darling_swift_compile("Test.arm64" objects
	OBJECT "${CMAKE_CURRENT_BINARY_DIR}/dir with space/Test.swift.o"
	MODULE "${CMAKE_CURRENT_BINARY_DIR}/dir with space/Test.swiftmodule"
	SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/a file.swift"
	COMMON -swift-version 5
	COMMENT "Compiling the test module")
add_custom_target(swiftTest ALL DEPENDS ${objects} "${CMAKE_CURRENT_BINARY_DIR}/dir with space/Test.swiftmodule")

_darling_swift_compile("RawSuffix.arm64" raw_suffix_objects
	OBJECT "${CMAKE_CURRENT_BINARY_DIR}/RawSuffix.swift.o"
	MODULE "${CMAKE_CURRENT_BINARY_DIR}/Raw.swiftmodule.bin"
	SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/a file.swift"
	COMMON -swift-version 5
	COMMENT "Compiling the raw suffix test module")
add_custom_target(swiftRawSuffix ALL DEPENDS ${raw_suffix_objects} "${CMAKE_CURRENT_BINARY_DIR}/Raw.swiftmodule.bin")

_darling_swift_compile("RawNoDot.arm64" raw_nodot_objects
	OBJECT "${CMAKE_CURRENT_BINARY_DIR}/RawNoDot.swift.o"
	MODULE "${CMAKE_CURRENT_BINARY_DIR}/Rawswiftmodule"
	SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/a file.swift"
	COMMON -swift-version 5
	COMMENT "Compiling the raw no-dot test module")
add_custom_target(swiftRawNoDot ALL DEPENDS ${raw_nodot_objects} "${CMAKE_CURRENT_BINARY_DIR}/Rawswiftmodule")
]=])

function(run)
	execute_process(COMMAND ${ARGN} RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
	if (NOT rc EQUAL 0)
		message(FATAL_ERROR "${ARGN} failed (${rc}):\n${out}\n${err}")
	endif()
	set(run_output "${out}" PARENT_SCOPE)
endfunction()

run("${CMAKE_COMMAND}" -G Ninja -S "${src}" -B "${bin}"
	"-DDARLING_ROOT=${root}" -DDARLING_SWIFT_WMO=ON)

# Case 1: .swiftmodule (including paths with spaces) emits .abi.json and tracks it as a build output.
set(test_log "${SCRATCH_DIR}/test-args.log")
set(ENV{FAKE_SWIFTC_LOG} "${test_log}")
run("${ninja}" -C "${bin}" swiftTest)
set(abi_file "${bin}/dir with space/Test.abi.json")
if (NOT EXISTS "${abi_file}")
	message(FATAL_ERROR "missing expected ABI descriptor: ${abi_file}")
endif()
file(READ "${test_log}" test_args)
string(FIND "\n${test_args}" "\n-emit-abi-descriptor-path\n${abi_file}\n" abi_arg_pos)
if (abi_arg_pos EQUAL -1)
	message(FATAL_ERROR "swiftc did not receive -emit-abi-descriptor-path ${abi_file}:\n${test_args}")
endif()
run("${ninja}" -C "${bin}" -n swiftTest)
if (NOT run_output MATCHES "no work to do")
	message(FATAL_ERROR "second build of swiftTest was not a no-op:\n${run_output}")
endif()
file(REMOVE "${abi_file}")
run("${ninja}" -C "${bin}" -n swiftTest)
if (run_output MATCHES "no work to do")
	message(FATAL_ERROR "removing ${abi_file} did not trigger a rebuild")
endif()
run("${ninja}" -C "${bin}" swiftTest)
if (NOT EXISTS "${abi_file}")
	message(FATAL_ERROR "rebuilding swiftTest did not recreate ${abi_file}")
endif()

# Case 2: near-miss non-.swiftmodule suffixes must not pass -emit-abi-descriptor-path.
foreach(target_name swiftRawSuffix swiftRawNoDot)
	set(raw_log "${SCRATCH_DIR}/${target_name}-args.log")
	set(ENV{FAKE_SWIFTC_LOG} "${raw_log}")
	run("${ninja}" -C "${bin}" "${target_name}")
	file(READ "${raw_log}" raw_args)
	string(FIND "\n${raw_args}" "\n-emit-abi-descriptor-path\n" raw_abi_pos)
	if (NOT raw_abi_pos EQUAL -1)
		message(FATAL_ERROR "${target_name} unexpectedly passed -emit-abi-descriptor-path:\n${raw_args}")
	endif()
	run("${ninja}" -C "${bin}" -n "${target_name}")
	if (NOT run_output MATCHES "no work to do")
		message(FATAL_ERROR "second build of ${target_name} was not a no-op:\n${run_output}")
	endif()
endforeach()

file(REMOVE_RECURSE "${SCRATCH_DIR}")
message(STATUS "swift-wmo-abi-descriptor: ok")

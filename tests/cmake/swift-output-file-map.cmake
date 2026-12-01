# Re-configuring must not make the Swift overlays rebuild: the output-file map that the parallel Swift compile
# job depends on is rewritten only when its content changes.
#
# Needs cmake and ninja, no Swift toolchain (a stand-in compiler writes the objects named in the map):
#   cmake -P tests/cmake/swift-output-file-map.cmake [-DSCRATCH_DIR=<empty dir for the scratch build>]
get_filename_component(root "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
if (NOT SCRATCH_DIR)
	if (DEFINED ENV{TMPDIR})
		set(SCRATCH_DIR "$ENV{TMPDIR}/darling-swift-output-file-map-test")
	else()
		set(SCRATCH_DIR "/tmp/darling-swift-output-file-map-test")
	endif()
endif()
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
foreach(name a b c)
	file(WRITE "${src}/${name}.swift" "// ${name}\n")
endforeach()

# Stand-in for swiftc: creates the objects of the output-file map and the module.
file(WRITE "${src}/fake-swiftc" [=[#!/bin/sh
while [ $# -gt 0 ]; do
	case "$1" in
	-output-file-map) map="$2"; shift ;;
	-emit-module-path) module="$2"; shift ;;
	esac
	shift
done
sed -n 's/.*"object": "\([^"]*\)".*/\1/p' "$map" | while read -r object; do
	mkdir -p "$(dirname "$object")"
	: > "$object"
done
mkdir -p "$(dirname "$module")"
: > "$module"
]=])
file(CHMOD "${src}/fake-swiftc" PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)

file(WRITE "${src}/CMakeLists.txt" [=[
cmake_minimum_required(VERSION 3.15)
project(swift_output_file_map_test NONE)
list(APPEND CMAKE_MODULE_PATH "${DARLING_ROOT}/cmake")
include(darling_swift)
set(SWIFT_COMPILER "${CMAKE_CURRENT_SOURCE_DIR}/fake-swiftc")
set(sources)
string(REPLACE "|" ";" names "${SWIFT_TEST_SOURCES}")
foreach(name IN LISTS names)
	list(APPEND sources "${CMAKE_CURRENT_SOURCE_DIR}/${name}.swift")
endforeach()
_darling_swift_compile("Test.arm64" objects
	OBJECT "${CMAKE_CURRENT_BINARY_DIR}/Test.swift.o"
	MODULE "${CMAKE_CURRENT_BINARY_DIR}/Test.swiftmodule"
	SOURCES ${sources} COMMON -swift-version 5 COMMENT "Compiling the test module")
add_custom_target(swiftTest ALL DEPENDS ${objects} "${CMAKE_CURRENT_BINARY_DIR}/Test.swiftmodule")
]=])

set(map "${bin}/swift-Test.arm64-output-file-map.json")
set(stamp "${SCRATCH_DIR}/stamp")

function(run)
	execute_process(COMMAND ${ARGN} RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
	if (NOT rc EQUAL 0)
		message(FATAL_ERROR "${ARGN} failed (${rc}):\n${out}\n${err}")
	endif()
	set(run_output "${out}" PARENT_SCOPE)
endfunction()

function(configure sources)
	run("${CMAKE_COMMAND}" -G Ninja -S "${src}" -B "${bin}" "-DDARLING_ROOT=${root}"
		-DDARLING_SWIFT_JOBS=2 -DDARLING_SWIFT_PARALLEL_MIN_SOURCES=1 "-DSWIFT_TEST_SOURCES=${sources}")
endfunction()

# The guarantees below only hold when the timestamps of consecutive steps differ.
function(tick)
	run("${CMAKE_COMMAND}" -E sleep 1.1)
endfunction()

configure("a|b")
file(READ "${map}" content)
set(expected "{\n  \"${src}/a.swift\": {\"object\": \"${bin}/swift-objects/Test.arm64/0.o\"},\n  \"${src}/b.swift\": {\"object\": \"${bin}/swift-objects/Test.arm64/1.o\"}\n}\n")
if (NOT content STREQUAL expected)
	message(FATAL_ERROR "the output-file map changed:\n${content}\nexpected:\n${expected}")
endif()
run("${ninja}" -C "${bin}")
if (NOT EXISTS "${bin}/swift-objects/Test.arm64/1.o")
	message(FATAL_ERROR "the stand-in compiler did not run")
endif()

tick()
file(TOUCH "${stamp}")
tick()
configure("a|b")
if (NOT "${stamp}" IS_NEWER_THAN "${map}" OR "${map}" IS_NEWER_THAN "${stamp}")
	message(FATAL_ERROR "the second configure rewrote the output-file map")
endif()
file(READ "${map}" content_again)
if (NOT content_again STREQUAL expected)
	message(FATAL_ERROR "the output-file map changed on the second configure")
endif()
run("${ninja}" -C "${bin}" -n swiftTest)
if (NOT run_output MATCHES "no work to do")
	message(FATAL_ERROR "the second configure leaves the Swift overlay out of date:\n${run_output}")
endif()

# A real change (another source) must still reach the map and rebuild the module.
configure("a|b|c")
file(READ "${map}" content_c)
if (NOT content_c MATCHES "c\\.swift\".*2\\.o")
	message(FATAL_ERROR "a new source did not reach the output-file map:\n${content_c}")
endif()
run("${ninja}" -C "${bin}" -n swiftTest)
if (run_output MATCHES "no work to do")
	message(FATAL_ERROR "a new source does not rebuild the Swift overlay")
endif()

file(REMOVE_RECURSE "${SCRATCH_DIR}")
message(STATUS "swift-output-file-map: ok")

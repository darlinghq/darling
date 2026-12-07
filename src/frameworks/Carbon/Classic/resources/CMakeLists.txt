# SPDX-License-Identifier: GPL-3.0-only
# ClassicSystem.rsrc: the resources a classic Mac OS application expects to find in the System file, written by
# Darling (see PROVENANCE.md) and compiled with Darling's own Rez (src/buildtools/Rez). The output is a data fork
# resource file: the raw bytes of a resource fork, which FSOpenResourceFile reads. The launcher puts it after the
# application in the resource chain.
#
# It is a host build: Rez is not part of the Darling build (src/buildtools/CMakeLists.txt) and needs Boost.Wave and
# bison. Configure this directory on its own with
#   cmake -S src/frameworks/Carbon/Classic/resources -B build -DCLASSIC_BUILD_REZ=ON
#   cmake --build build && ctest --test-dir build --output-on-failure
# or pass an existing Rez with -DCLASSIC_REZ=/path/to/Rez. Without either, no target is defined.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	cmake_minimum_required(VERSION 3.16)  # SKIP_RETURN_CODE, FIXTURES_SETUP
	project(classic-system-resources C CXX)
	enable_testing()
endif()

option(CLASSIC_BUILD_REZ "Build Rez from src/buildtools/Rez" OFF)
set(CLASSIC_REZ "" CACHE FILEPATH "An existing Rez executable")

if(CLASSIC_BUILD_REZ)
	add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../../../buildtools/Rez rez)
	set(_rez Rez)
elseif(CLASSIC_REZ)
	set(_rez ${CLASSIC_REZ})
else()
	message(STATUS "ClassicSystem.rsrc: no Rez (set CLASSIC_BUILD_REZ=ON or CLASSIC_REZ), not built")
	return()
endif()

set(CLASSIC_SYSTEM_SOURCES
	Patterns.r
	Cursors.r
	Icons.r
	Keyboard.r
	NumberAndDate.r
	StringManipulation.r
	Tokens.r
)

set(_fork_dir ${CMAKE_CURRENT_BINARY_DIR}/rez-out)
set(CLASSIC_SYSTEM_RSRC ${CMAKE_CURRENT_BINARY_DIR}/ClassicSystem.rsrc)
list(TRANSFORM CLASSIC_SYSTEM_SOURCES PREPEND ${CMAKE_CURRENT_SOURCE_DIR}/ OUTPUT_VARIABLE _sources)

# Rez writes a Basilisk II style file set on Linux: an empty data fork in rez-out/ClassicSystem and the resource
# fork in rez-out/.rsrc/ClassicSystem, which is the file we ship.
add_custom_command(OUTPUT ${CLASSIC_SYSTEM_RSRC}
	COMMAND ${CMAKE_COMMAND} -E make_directory ${_fork_dir}
	COMMAND ${_rez} -o ${_fork_dir}/ClassicSystem ${_sources}
	COMMAND ${CMAKE_COMMAND} -E copy ${_fork_dir}/.rsrc/ClassicSystem ${CLASSIC_SYSTEM_RSRC}
	DEPENDS ${_rez} ${_sources}
	COMMENT "Rez ClassicSystem.rsrc"
	VERBATIM)
add_custom_target(ClassicSystem ALL DEPENDS ${CLASSIC_SYSTEM_RSRC})

find_package(Python3 QUIET COMPONENTS Interpreter)
if(Python3_EXECUTABLE)
	add_test(NAME classic_system_build
		COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target ClassicSystem)
	set_tests_properties(classic_system_build PROPERTIES FIXTURES_SETUP classic_system TIMEOUT 600)
	add_test(NAME classic_system
		COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/classic_system_test.py ${CLASSIC_SYSTEM_RSRC})
	set_tests_properties(classic_system PROPERTIES FIXTURES_REQUIRED classic_system TIMEOUT 60)
endif()

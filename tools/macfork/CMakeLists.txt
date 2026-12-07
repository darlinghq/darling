# SPDX-License-Identifier: GPL-3.0-only
# macfork unpacks MacBinary, AppleSingle, AppleDouble and BinHex files into a data fork file with the
# com.apple.ResourceFork and com.apple.FinderInfo extended attributes that Darling's Resource Manager reads.
# It is a host tool: plain C++17, no Darling build needed. Configure this directory on its own with
#   cmake -S tools/macfork -B build && cmake --build build && ctest --test-dir build --output-on-failure
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	cmake_minimum_required(VERSION 3.16)  # SKIP_RETURN_CODE
	project(macfork C CXX)
	enable_testing()
endif()

# the CRC-16 of MacBinary and BinHex, shared with Rez
set(REZ_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../src/buildtools/Rez)

add_executable(macfork macfork.cc container.cc binhex.cc)
target_include_directories(macfork PRIVATE ${REZ_DIR}/ResourceFiles)
target_compile_features(macfork PRIVATE cxx_std_17)
target_compile_options(macfork PRIVATE -Wall -Wextra -Wpedantic)

if(NOT Python3_EXECUTABLE)
	find_package(Python3 QUIET COMPONENTS Interpreter)
endif()
if(Python3_EXECUTABLE)
	# fails fsetxattr on demand, for the filesystems that refuse big or all attributes
	add_library(macfork_xattr_shim SHARED tests/xattr_shim.c)
	target_link_libraries(macfork_xattr_shim PRIVATE ${CMAKE_DL_LIBS})

	# Unpacking needs a filesystem with user extended attributes; the test exits 77 (SKIP) without one.
	add_test(NAME macfork
		COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/macfork_test.py $<TARGET_FILE:macfork> containers
			$<TARGET_FILE:macfork_xattr_shim>)
	set_tests_properties(macfork PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)

	# The containers that Rez writes are the fixtures of the macfork_rez test. Rez is not part of the Darling build
	# (src/buildtools/CMakeLists.txt), so it is built here on request; it needs Boost.Wave and bison.
	option(MACFORK_BUILD_REZ "Build Rez for the macfork_rez test" OFF)
	set(MACFORK_REZ "")
	if(MACFORK_BUILD_REZ)
		add_subdirectory(${REZ_DIR} rez)
		set(MACFORK_REZ $<TARGET_FILE:Rez>)
	endif()
	# exits 77 (SKIP) without Rez
	add_test(NAME macfork_rez
		COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/macfork_test.py $<TARGET_FILE:macfork> rez "${MACFORK_REZ}")
	set_tests_properties(macfork_rez PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
endif()

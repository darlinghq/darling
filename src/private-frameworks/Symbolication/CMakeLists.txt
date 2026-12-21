# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(Symbolication)

remove_sdk_framework(Symbolication
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(Symbolication
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/Symbolication"
	PRIVATE
)

add_framework(Symbolication
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/VMUSampler.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_include_directories(Symbolication PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test, run by ctest in a prefix: ctest -R Symbolication
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(Symbolication_test "${CMAKE_SOURCE_DIR}/tests/src/symbolication.m")
	target_include_directories(Symbolication_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(Symbolication_test system objc Foundation Symbolication)
	add_test(NAME Symbolication COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:Symbolication_test>)
	set_tests_properties(Symbolication PROPERTIES TIMEOUT 60)
endif()

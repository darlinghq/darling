# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(CPMS)

remove_sdk_framework(CPMS
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CPMS
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/CPMS"
	PRIVATE
)

add_framework(CPMS
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/CPMS.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_include_directories(CPMS PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test, run by ctest in a prefix: ctest -R CPMS
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(CPMS_test "${CMAKE_SOURCE_DIR}/tests/src/cpms.m")
	target_include_directories(CPMS_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(CPMS_test system objc Foundation CPMS)
	add_test(NAME CPMS COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:CPMS_test>)
	set_tests_properties(CPMS PROPERTIES TIMEOUT 60)
endif()

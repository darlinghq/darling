# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(DAAPKit)

remove_sdk_framework(DAAPKit
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(DAAPKit
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/DAAPKit"
	PRIVATE
)

add_framework(DAAPKit
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/DAAPKit.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
)
target_include_directories(DAAPKit PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test, run by ctest in a prefix: ctest -R DAAPKit
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(DAAPKit_test "${CMAKE_SOURCE_DIR}/tests/src/daapkit.m")
	target_include_directories(DAAPKit_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(DAAPKit_test objc Foundation DAAPKit)
	add_test(NAME DAAPKit COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:DAAPKit_test>)
	set_tests_properties(DAAPKit PROPERTIES TIMEOUT 60)
endif()

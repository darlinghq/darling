# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(RevealCore)

remove_sdk_framework(RevealCore
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(RevealCore
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/RevealCore"
	PRIVATE
)

add_framework(RevealCore
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/RevealCore.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
)
target_include_directories(RevealCore PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test, run by ctest in a prefix: ctest -R RevealCore
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(RevealCore_test "${CMAKE_SOURCE_DIR}/tests/src/revealcore.m")
	target_include_directories(RevealCore_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(RevealCore_test system objc Foundation RevealCore)
	add_test(NAME RevealCore COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:RevealCore_test>)
	set_tests_properties(RevealCore PROPERTIES TIMEOUT 60)
endif()

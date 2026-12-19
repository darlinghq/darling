# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(BulkSymbolication)

remove_sdk_framework(BulkSymbolication
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(BulkSymbolication
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/BulkSymbolication"
	PRIVATE
)

add_framework(BulkSymbolication
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/BKSACOAuthCredentials.m
		src/BKSAppleConnectCredentials.m
		src/BKSDyldSharedCacheLayoutRequest.m
		src/BKSJob.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_include_directories(BulkSymbolication PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test, run by ctest in a prefix: ctest -R BulkSymbolication
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(BulkSymbolication_test "${CMAKE_SOURCE_DIR}/tests/src/bulksymbolication.m")
	target_include_directories(BulkSymbolication_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(BulkSymbolication_test system objc Foundation BulkSymbolication)
	add_test(NAME BulkSymbolication COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:BulkSymbolication_test>)
	set_tests_properties(BulkSymbolication PROPERTIES TIMEOUT 60)
endif()

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(CallstackAnalysis)

remove_sdk_framework(CallstackAnalysis
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CallstackAnalysis
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/CallstackAnalysis"
	PRIVATE
)

add_framework(CallstackAnalysis
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/TPCCallstackMatching.m
		src/TPCMatchDetails.m
		src/TPCSignatureStore.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_include_directories(CallstackAnalysis PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test, run by ctest in a prefix: ctest -R CallstackAnalysis
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(CallstackAnalysis_test "${CMAKE_SOURCE_DIR}/tests/src/callstackanalysis.m")
	target_include_directories(CallstackAnalysis_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(CallstackAnalysis_test system objc Foundation CallstackAnalysis)
	add_test(NAME CallstackAnalysis COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:CallstackAnalysis_test>)
	set_tests_properties(CallstackAnalysis PROPERTIES TIMEOUT 60)
endif()

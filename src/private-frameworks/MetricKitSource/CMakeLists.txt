# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(MetricKitSource)

remove_sdk_framework(MetricKitSource
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(MetricKitSource
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/MetricKitSource"
	PRIVATE
)

add_framework(MetricKitSource
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/MXSourceManager.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_include_directories(MetricKitSource PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test, run by ctest in a prefix: ctest -R MetricKitSource
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(MetricKitSource_test "${CMAKE_SOURCE_DIR}/tests/src/metrickitsource.m")
	target_include_directories(MetricKitSource_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(MetricKitSource_test system objc Foundation MetricKitSource)
	add_test(NAME MetricKitSource COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:MetricKitSource_test>)
	set_tests_properties(MetricKitSource PROPERTIES TIMEOUT 60)
endif()

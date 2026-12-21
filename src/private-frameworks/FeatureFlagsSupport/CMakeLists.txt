# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(FeatureFlagsSupport)

remove_sdk_framework(FeatureFlagsSupport
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(FeatureFlagsSupport
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/FeatureFlagsSupport"
	PRIVATE
)

add_framework(FeatureFlagsSupport
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/FFConfiguration.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_include_directories(FeatureFlagsSupport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test, run by ctest in a prefix: ctest -R FeatureFlagsSupport
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(FeatureFlagsSupport_test "${CMAKE_SOURCE_DIR}/tests/src/featureflagssupport.m")
	target_include_directories(FeatureFlagsSupport_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(FeatureFlagsSupport_test system objc Foundation FeatureFlagsSupport)
	add_test(NAME FeatureFlagsSupport COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:FeatureFlagsSupport_test>)
	set_tests_properties(FeatureFlagsSupport PROPERTIES TIMEOUT 60)
endif()

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(FaceTimeNameUtility)

remove_sdk_framework(FaceTimeNameUtility
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(FaceTimeNameUtility
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/FaceTimeNameUtility"
	PRIVATE
)

add_framework(FaceTimeNameUtility
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/FaceTimeNameUtility.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
)

target_include_directories(FaceTimeNameUtility PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test, run by ctest in a prefix: ctest -R FaceTimeNameUtility
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(FaceTimeNameUtility_test "${CMAKE_SOURCE_DIR}/tests/src/facetimenameutility.m")
	target_include_directories(FaceTimeNameUtility_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(FaceTimeNameUtility_test objc Foundation FaceTimeNameUtility)
	add_test(NAME FaceTimeNameUtility COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:FaceTimeNameUtility_test>)
	set_tests_properties(FaceTimeNameUtility PROPERTIES TIMEOUT 60)
endif()

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(PhotosensitivityProcessing)

remove_sdk_framework(PhotosensitivityProcessing
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(PhotosensitivityProcessing
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/PhotosensitivityProcessing"
	PRIVATE
)

add_framework(PhotosensitivityProcessing
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/PSEVideoProcessor.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_include_directories(PhotosensitivityProcessing PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test, run by ctest in a prefix: ctest -R PhotosensitivityProcessing
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(PhotosensitivityProcessing_test "${CMAKE_SOURCE_DIR}/tests/src/photosensitivityprocessing.m")
	target_include_directories(PhotosensitivityProcessing_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(PhotosensitivityProcessing_test system objc Foundation PhotosensitivityProcessing)
	add_test(NAME PhotosensitivityProcessing COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:PhotosensitivityProcessing_test>)
	set_tests_properties(PhotosensitivityProcessing PROPERTIES TIMEOUT 60)
endif()

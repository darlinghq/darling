# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(TranslationUIServices)

remove_sdk_framework(TranslationUIServices
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(TranslationUIServices
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/TranslationUIServices"
	PRIVATE
)

add_framework(TranslationUIServices
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/TranslationUIServices.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
		AppKit
		ViewBridge
)
target_include_directories(TranslationUIServices PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test, run by ctest in a prefix: ctest -R TranslationUIServices
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(TranslationUIServices_test "${CMAKE_SOURCE_DIR}/tests/src/translationuiservices.m")
	target_include_directories(TranslationUIServices_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(TranslationUIServices_test system objc Foundation AppKit ViewBridge TranslationUIServices)
	add_test(NAME TranslationUIServices COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:TranslationUIServices_test>)
	set_tests_properties(TranslationUIServices PROPERTIES TIMEOUT 60)
endif()

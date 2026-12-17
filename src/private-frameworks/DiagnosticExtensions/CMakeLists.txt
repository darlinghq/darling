# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(DiagnosticExtensions)

remove_sdk_framework(DiagnosticExtensions
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(DiagnosticExtensions
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/DiagnosticExtensions"
	PRIVATE
)

add_framework(DiagnosticExtensions
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/DEAttachmentItem.m
		src/DEExtensionProvider.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_include_directories(DiagnosticExtensions PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test, run by ctest in a prefix: ctest -R DiagnosticExtensions
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(DiagnosticExtensions_test "${CMAKE_SOURCE_DIR}/tests/src/diagnosticextensions.m")
	target_include_directories(DiagnosticExtensions_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(DiagnosticExtensions_test system objc Foundation DiagnosticExtensions)
	add_test(NAME DiagnosticExtensions COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:DiagnosticExtensions_test>)
	set_tests_properties(DiagnosticExtensions PROPERTIES TIMEOUT 60)
endif()

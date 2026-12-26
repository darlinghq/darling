# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(AppleCVA)

set(DYLIB_COMPAT_VERSION "1002.101.0")
set(DYLIB_CURRENT_VERSION "1002.101.0")
set(FRAMEWORK_VERSION "A")

add_framework(AppleCVA
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/AppleCVA.c

	DEPENDENCIES
		system
		CoreFoundation
)

# Guest regression test, run by ctest in a prefix: ctest -R AppleCVA
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(AppleCVA_test "${CMAKE_SOURCE_DIR}/tests/src/applecva.c")
	add_dependencies(AppleCVA_test AppleCVA)
	target_link_libraries(AppleCVA_test system CoreFoundation)
	add_test(NAME AppleCVA COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:AppleCVA_test>)
	set_tests_properties(AppleCVA PROPERTIES TIMEOUT 60)
endif()

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(OAuth)

remove_sdk_framework(OAuth
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "25.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(OAuth
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/OAuth"
	PRIVATE
)

add_framework(OAuth
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/OAuth.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
)
target_include_directories(OAuth PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test, run by ctest in a prefix: ctest -R OAuth
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(OAuth_test "${CMAKE_SOURCE_DIR}/tests/src/oauth.m")
	target_include_directories(OAuth_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(OAuth_test system objc Foundation OAuth)
	add_test(NAME OAuth COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:OAuth_test>)
	set_tests_properties(OAuth PROPERTIES TIMEOUT 60)
endif()

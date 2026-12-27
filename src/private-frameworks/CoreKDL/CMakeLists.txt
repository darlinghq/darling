# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(CoreKDL)

remove_sdk_framework(CoreKDL
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CoreKDL
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/CoreKDL"
	PRIVATE
)

add_framework(CoreKDL
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/CoreKDL.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_include_directories(CoreKDL PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test, run by ctest in a prefix: ctest -R CoreKDL
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(CoreKDL_test "${CMAKE_SOURCE_DIR}/tests/src/corekdl.m")
	target_include_directories(CoreKDL_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(CoreKDL_test objc Foundation CoreKDL)
	add_test(NAME CoreKDL COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:CoreKDL_test>)
	set_tests_properties(CoreKDL PROPERTIES TIMEOUT 60)
endif()

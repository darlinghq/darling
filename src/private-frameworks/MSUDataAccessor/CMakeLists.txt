# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(MSUDataAccessor)

remove_sdk_framework(MSUDataAccessor
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(MSUDataAccessor
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/MSUDataAccessor"
	PRIVATE
)

add_framework(MSUDataAccessor
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/MSUDataAccessor.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_include_directories(MSUDataAccessor PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test, run by ctest in a prefix: ctest -R MSUDataAccessor
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(MSUDataAccessor_test "${CMAKE_SOURCE_DIR}/tests/src/msudataaccessor.m")
	target_include_directories(MSUDataAccessor_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(MSUDataAccessor_test system objc Foundation MSUDataAccessor)
	add_test(NAME MSUDataAccessor COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:MSUDataAccessor_test>)
	set_tests_properties(MSUDataAccessor PROPERTIES TIMEOUT 60)
endif()

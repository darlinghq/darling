# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(iCalendar)

remove_sdk_framework(iCalendar
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(iCalendar
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/iCalendar"
	PRIVATE
)

add_framework(iCalendar
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/ICSDuration.m
		src/ICSRecurrenceRule.m
		src/ICSComponents.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_include_directories(iCalendar PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test, run by ctest in a prefix: ctest -R iCalendar
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(iCalendar_test "${CMAKE_SOURCE_DIR}/tests/src/icalendar.m")
	target_include_directories(iCalendar_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(iCalendar_test system objc Foundation iCalendar)
	add_test(NAME iCalendar COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:iCalendar_test>)
	set_tests_properties(iCalendar PROPERTIES TIMEOUT 60)
endif()

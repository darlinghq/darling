# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(UserNotificationsSettings)

remove_sdk_framework(UserNotificationsSettings
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(UserNotificationsSettings
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/UserNotificationsSettings"
	PRIVATE
)

add_framework(UserNotificationsSettings
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/UserNotificationsSettings.m

	DEPENDENCIES
		system
		objc
		CoreServices
		Foundation
		UserNotifications
		CoreFoundation
)
target_include_directories(UserNotificationsSettings PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test (64-bit only), run by ctest in a prefix: ctest -R UserNotificationsSettings
if(ENABLE_TESTS AND DARLING_ARCHS_64BIT)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(UserNotificationsSettings_test ARCHS ${DARLING_ARCHS_64BIT}
		SOURCES "${CMAKE_SOURCE_DIR}/tests/src/usernotificationssettings.m")
	target_include_directories(UserNotificationsSettings_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(UserNotificationsSettings_test system objc Foundation UserNotificationsSettings)
	add_test(NAME UserNotificationsSettings COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:UserNotificationsSettings_test>)
	set_tests_properties(UserNotificationsSettings PROPERTIES TIMEOUT 60)
endif()

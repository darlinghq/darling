# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(SocialServices)

remove_sdk_framework(SocialServices
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "0.0.0")
set(DYLIB_CURRENT_VERSION "0.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(SocialServices
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/SocialServices"
	PRIVATE
)

add_framework(SocialServices
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/SocialServices.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_include_directories(SocialServices PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test, run by ctest in a prefix: ctest -R SocialServices
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(SocialServices_test "${CMAKE_SOURCE_DIR}/tests/src/socialservices.m")
	target_include_directories(SocialServices_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(SocialServices_test objc Foundation SocialServices)
	add_test(NAME SocialServices COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:SocialServices_test>)
	set_tests_properties(SocialServices PROPERTIES TIMEOUT 60)
endif()

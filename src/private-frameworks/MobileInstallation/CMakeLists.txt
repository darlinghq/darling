# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(MobileInstallation)

remove_sdk_framework(MobileInstallation
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(MobileInstallation
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/MobileInstallation"
	PRIVATE
)

add_framework(MobileInstallation
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/MIInstallOptions.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_include_directories(MobileInstallation PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test, run by ctest in a prefix: ctest -R MobileInstallation
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(MobileInstallation_test "${CMAKE_SOURCE_DIR}/tests/src/mobileinstallation.m")
	target_include_directories(MobileInstallation_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(MobileInstallation_test system objc Foundation MobileInstallation)
	add_test(NAME MobileInstallation COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:MobileInstallation_test>)
	set_tests_properties(MobileInstallation PROPERTIES TIMEOUT 60)
endif()

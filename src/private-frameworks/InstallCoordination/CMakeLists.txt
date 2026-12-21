# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(InstallCoordination)

remove_sdk_framework(InstallCoordination
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(InstallCoordination
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/InstallCoordination"
	PRIVATE
)

add_framework(InstallCoordination
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/IXAppInstallCoordinator.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_include_directories(InstallCoordination PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test, run by ctest in a prefix: ctest -R InstallCoordination
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(InstallCoordination_test "${CMAKE_SOURCE_DIR}/tests/src/installcoordination.m")
	target_include_directories(InstallCoordination_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(InstallCoordination_test system objc Foundation InstallCoordination)
	add_test(NAME InstallCoordination COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:InstallCoordination_test>)
	set_tests_properties(InstallCoordination PROPERTIES TIMEOUT 60)
endif()

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(AcousticMaterials)

remove_sdk_framework(AcousticMaterials
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "24.0.1")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(AcousticMaterials
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AcousticMaterials"
	PRIVATE
)

add_framework(AcousticMaterials
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/AcousticMaterials.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
)
target_include_directories(AcousticMaterials PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test, run by ctest in a prefix: ctest -R AcousticMaterials
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(AcousticMaterials_test "${CMAKE_SOURCE_DIR}/tests/src/acousticmaterials.m")
	target_include_directories(AcousticMaterials_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(AcousticMaterials_test system objc Foundation AcousticMaterials)
	add_test(NAME AcousticMaterials COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:AcousticMaterials_test>)
	set_tests_properties(AcousticMaterials PROPERTIES TIMEOUT 60)
endif()

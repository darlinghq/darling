# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(RegulatoryDomain)

remove_sdk_framework(RegulatoryDomain
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(RegulatoryDomain
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/RegulatoryDomain"
	PRIVATE
)

add_framework(RegulatoryDomain
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/RegulatoryDomain.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
)
target_include_directories(RegulatoryDomain PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test, run by ctest in a prefix: ctest -R RegulatoryDomain
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(RegulatoryDomain_test "${CMAKE_SOURCE_DIR}/tests/src/regulatorydomain.m")
	target_include_directories(RegulatoryDomain_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(RegulatoryDomain_test system objc Foundation RegulatoryDomain)
	add_test(NAME RegulatoryDomain COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:RegulatoryDomain_test>)
	set_tests_properties(RegulatoryDomain PROPERTIES TIMEOUT 60)
endif()

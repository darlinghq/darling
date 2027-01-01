# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(ExchangeSyncExpress)

remove_sdk_framework(ExchangeSyncExpress
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(ExchangeSyncExpress
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/ExchangeSyncExpress"
	PRIVATE
)

add_framework(ExchangeSyncExpress
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/ExchangeSyncExpress.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
)
target_include_directories(ExchangeSyncExpress PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test, run by ctest in a prefix: ctest -R ExchangeSyncExpress
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(ExchangeSyncExpress_test "${CMAKE_SOURCE_DIR}/tests/src/exchangesyncexpress.m")
	target_include_directories(ExchangeSyncExpress_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(ExchangeSyncExpress_test system objc Foundation ExchangeSyncExpress)
	add_test(NAME ExchangeSyncExpress COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:ExchangeSyncExpress_test>)
	set_tests_properties(ExchangeSyncExpress PROPERTIES TIMEOUT 60)
endif()

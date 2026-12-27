# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(AppleMediaServices)

remove_sdk_framework(AppleMediaServices
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")
set(DARLING_LIB_64BIT_ONLY TRUE)

generate_sdk_framework(AppleMediaServices
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AppleMediaServices"
	PRIVATE
)

add_framework(AppleMediaServices
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/ACAccountStore+AMS.m
		src/AMSBag.m
		src/AMSConstants.m
		src/AMSPromise.m
		src/AMSPushHandler.m
		src/AMSStubClasses.m

	DEPENDENCIES
		system
		objc
		Foundation
		Accounts
)

target_include_directories(AppleMediaServices PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_options(AppleMediaServices PRIVATE -fobjc-arc)

# Guest regression test, run by ctest in a prefix: ctest -R AppleMediaServices
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(AppleMediaServices_test "${CMAKE_SOURCE_DIR}/tests/src/applemediaservices.m")
	target_include_directories(AppleMediaServices_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(AppleMediaServices_test system objc Foundation AppleMediaServices)
	add_test(NAME AppleMediaServices COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:AppleMediaServices_test>)
	set_tests_properties(AppleMediaServices PROPERTIES TIMEOUT 60)
	add_darling_executable(AppleMediaServices_symbols_test "${CMAKE_SOURCE_DIR}/tests/src/applemediaservices_symbols.m")
	target_link_libraries(AppleMediaServices_symbols_test system objc Foundation AppleMediaServices)
	add_test(NAME AppleMediaServices_symbols COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:AppleMediaServices_symbols_test>)
	set_tests_properties(AppleMediaServices_symbols PROPERTIES TIMEOUT 60)
	foreach (name IN ITEMS account_stores promise)
		add_darling_executable(AppleMediaServices_${name}_test "${CMAKE_SOURCE_DIR}/tests/src/applemediaservices_${name}.m")
		target_compile_options(AppleMediaServices_${name}_test PRIVATE -fobjc-arc)
		target_link_libraries(AppleMediaServices_${name}_test system objc Foundation Accounts AppleMediaServices)
		add_test(NAME AppleMediaServices_${name} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:AppleMediaServices_${name}_test>)
		set_tests_properties(AppleMediaServices_${name} PROPERTIES TIMEOUT 120)
	endforeach()
endif()

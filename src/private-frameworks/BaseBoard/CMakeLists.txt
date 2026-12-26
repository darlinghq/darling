# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(BaseBoard)

remove_sdk_framework(BaseBoard
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(BaseBoard
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/BaseBoard"
	PRIVATE
)

add_framework(BaseBoard
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/BSAction.m
		src/BSAuditToken.m
		src/BSObjCProtocol.m
		src/BSProcessHandle.m
		src/BSSettings.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_include_directories(BaseBoard PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test, run by ctest in a prefix: ctest -R BaseBoard
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(BaseBoard_test "${CMAKE_SOURCE_DIR}/tests/src/baseboard.m")
	target_include_directories(BaseBoard_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(BaseBoard_test system objc Foundation BaseBoard)
	add_darling_executable(BaseBoardActions_test "${CMAKE_SOURCE_DIR}/tests/src/baseboard-actions.m")
	target_include_directories(BaseBoardActions_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(BaseBoardActions_test system objc Foundation BaseBoard)
	add_test(NAME BaseBoardActions COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:BaseBoardActions_test>)
	set_tests_properties(BaseBoardActions PROPERTIES TIMEOUT 60)
	add_test(NAME BaseBoard COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:BaseBoard_test>)
	set_tests_properties(BaseBoard PROPERTIES TIMEOUT 60)
endif()

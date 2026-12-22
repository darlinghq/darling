# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(GraphVisualizer)

remove_sdk_framework(GraphVisualizer
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(GraphVisualizer
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/GraphVisualizer"
	PRIVATE
)

add_framework(GraphVisualizer
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/GVGraph.m
		src/GVLayout.m
		src/GVNode.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_include_directories(GraphVisualizer PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Guest regression test, run by ctest in a prefix: ctest -R GraphVisualizer
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(GraphVisualizer_test "${CMAKE_SOURCE_DIR}/tests/src/graphvisualizer.m")
	target_include_directories(GraphVisualizer_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(GraphVisualizer_test system objc Foundation GraphVisualizer)
	add_test(NAME GraphVisualizer COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:GraphVisualizer_test>)
	set_tests_properties(GraphVisualizer PROPERTIES TIMEOUT 60)
endif()

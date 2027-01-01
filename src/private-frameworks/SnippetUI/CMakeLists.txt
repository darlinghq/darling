# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(SnippetUI)

remove_sdk_framework(SnippetUI
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")
set(DARLING_LIB_64BIT_ONLY TRUE)

generate_sdk_framework(SnippetUI
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/SnippetUI"
	PRIVATE
)

add_framework(SnippetUI
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/SnippetUI.c

	DEPENDENCIES
		system

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET AppKit AND TARGET swiftAppKit AND TARGET swiftFoundation)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(SnippetUI
		SOURCES
			swift/SnippetUI.swift
		MODULES AppKit Foundation
		MODULE_SUBDIR SnippetUI
		FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap)
	target_sources(SnippetUI PRIVATE ${SnippetUI_OBJECT})
	set_property(TARGET SnippetUI APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(SnippetUI PRIVATE
		AppKit
		objc
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"$<TARGET_FILE:swiftFoundation>")
	add_dependencies(SnippetUI AppKit swiftAppKit swiftFoundation)
endif()

if(ENABLE_TESTS AND DARLING_ARCHS_64BIT)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(minimal_pfw_wave1_e_test "${CMAKE_SOURCE_DIR}/tests/src/minimal_pfw_wave1_e.c")
	target_link_libraries(minimal_pfw_wave1_e_test system)
	add_test(NAME minimal_pfw_wave1_e COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:minimal_pfw_wave1_e_test>)
	set_tests_properties(minimal_pfw_wave1_e PROPERTIES TIMEOUT 60)
endif()

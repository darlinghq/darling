# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(FindMyLocate)

remove_sdk_framework(FindMyLocate
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")
set(DARLING_LIB_64BIT_ONLY TRUE)

generate_sdk_framework(FindMyLocate
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/FindMyLocate"
	PRIVATE
)

add_framework(FindMyLocate
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/FindMyLocate.c

	DEPENDENCIES
		system

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftDarwin)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(FindMyLocate
		SOURCES
			swift/FindMyLocate.swift
		MODULES Darwin
		MODULE_SUBDIR FindMyLocate
		FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap)
	target_sources(FindMyLocate PRIVATE ${FindMyLocate_OBJECT})
	set_property(TARGET FindMyLocate APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(FindMyLocate PRIVATE
		objc
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
	add_dependencies(FindMyLocate swiftDarwin)
endif()

if(ENABLE_TESTS AND DARLING_ARCHS_64BIT)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(minimal_pfw_wave1_c_test "${CMAKE_SOURCE_DIR}/tests/src/minimal_pfw_wave1_c.c")
	target_link_libraries(minimal_pfw_wave1_c_test system)
	add_test(NAME minimal_pfw_wave1_c COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:minimal_pfw_wave1_c_test>)
	set_tests_properties(minimal_pfw_wave1_c PROPERTIES TIMEOUT 60)
endif()

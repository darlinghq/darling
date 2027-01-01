# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(AccessibilityUtilities)

remove_sdk_framework(AccessibilityUtilities
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")
set(DARLING_LIB_64BIT_ONLY TRUE)

generate_sdk_framework(AccessibilityUtilities
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AccessibilityUtilities"
	PRIVATE
)

add_framework(AccessibilityUtilities
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/AccessibilityUtilities.m

	DEPENDENCIES
		system
		objc
		Foundation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(AccessibilityUtilities PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(AccessibilityUtilities PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT
		AND TARGET swiftFoundation AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(AccessibilityUtilities
		SOURCES
			swift/AXSettings.swift
		MODULES Foundation ObjectiveC Darwin
		MODULE_SUBDIR AccessibilityUtilities
		FLAGS -enable-library-evolution
			-Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/shim/module.modulemap"
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap"
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	target_sources(AccessibilityUtilities PRIVATE ${AccessibilityUtilities_OBJECT})
	set_property(TARGET AccessibilityUtilities APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(AccessibilityUtilities PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
	foreach (module IN ITEMS Foundation ObjectiveC Darwin)
		target_link_libraries(AccessibilityUtilities PRIVATE "$<TARGET_FILE:swift${module}>")
		add_dependencies(AccessibilityUtilities swift${module})
	endforeach()
else()
	target_compile_definitions(AccessibilityUtilities PRIVATE AX_NO_SWIFT=1)
endif()

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(AccessibilitySettingsUI)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(AccessibilitySettingsUI
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/AccessibilitySettingsUI.c

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftSwiftUI AND TARGET swiftFoundation AND TARGET swiftObjectiveC)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_SOURCE_DIR}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(AccessibilitySettingsUI
		SOURCES
			swift/AccessibilitySettingsUI.swift
		MODULES SwiftUI Foundation ObjectiveC
		MODULE_SUBDIR AccessibilitySettingsUI
		FLAGS ${swiftui_flags} -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/swift/Shims/module.modulemap"
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap")
	target_sources(AccessibilitySettingsUI PRIVATE ${AccessibilitySettingsUI_OBJECT})
	set_property(TARGET AccessibilitySettingsUI APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(AccessibilitySettingsUI PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
	foreach (module IN ITEMS Foundation SwiftUI ObjectiveC)
		target_link_libraries(AccessibilitySettingsUI PRIVATE "$<TARGET_FILE:swift${module}>")
		add_dependencies(AccessibilitySettingsUI swift${module})
	endforeach()
	target_link_options(AccessibilitySettingsUI PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")
endif()

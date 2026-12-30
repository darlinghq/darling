# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(AppleMediaServicesUIKitInternal)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(AppleMediaServicesUIKitInternal
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/AppleMediaServicesUIKitInternal.c

	DEPENDENCIES
		system
		objc
		Foundation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftSwiftUI AND TARGET swiftFoundation)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_SOURCE_DIR}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(AppleMediaServicesUIKitInternal
		SOURCES
			swift/AppleMediaServicesUIKitInternal.swift
		MODULES SwiftUI Foundation
		MODULE_SUBDIR AppleMediaServicesUIKitInternal
		FLAGS ${swiftui_flags} -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap")
	target_sources(AppleMediaServicesUIKitInternal PRIVATE ${AppleMediaServicesUIKitInternal_OBJECT})
	set_property(TARGET AppleMediaServicesUIKitInternal APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(AppleMediaServicesUIKitInternal PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
	# By file: the targets would also link the libraries that they link themselves.
	foreach (module IN ITEMS Foundation SwiftUI)
		target_link_libraries(AppleMediaServicesUIKitInternal PRIVATE "$<TARGET_FILE:swift${module}>")
		add_dependencies(AppleMediaServicesUIKitInternal swift${module})
	endforeach()
	# Linked by file, SwiftUI does not pass on where the libraries that it re-exports are in the build directory.
	target_link_options(AppleMediaServicesUIKitInternal PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")
endif()

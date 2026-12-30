# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(MediaCoreUI)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(MediaCoreUI
	IOSSUPPORT
	PRIVATE
	CURRENT_VERSION
	VERSION "A"

	SOURCES
		src/MediaCoreUI.c

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
		CoreGraphics
		UIKitCore

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftSwiftUI AND TARGET swiftCombine AND TARGET swiftFoundation AND TARGET swiftCoreGraphics AND TARGET swiftAppIntents AND TARGET UIKitCore)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_SOURCE_DIR}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(MediaCoreUI
		SOURCES
			swift/CoreExtensionsAndMetrics.swift
			swift/UIViewsAndComponents.swift
			swift/LookupAndLayout.swift
			swift/NowPlayingArtworkAndQueue.swift
			swift/NowPlayingViewModel.swift
			swift/NowPlayingController.swift
		MODULES SwiftUI Combine Foundation CoreGraphics AppIntents
		MODULE_SUBDIR iOSSupport
		SUBDIR_MODULES iOSSupport/UIKit
		FLAGS ${swiftui_flags}
			-F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
			-Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/swift/Shims/module.modulemap"
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap"
			-enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	target_sources(MediaCoreUI PRIVATE ${MediaCoreUI_OBJECT})
	set_property(TARGET MediaCoreUI APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(MediaCoreUI PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
	foreach (module IN ITEMS SwiftUI Combine Foundation CoreGraphics AppIntents)
		target_link_libraries(MediaCoreUI PRIVATE "$<TARGET_FILE:swift${module}>")
		add_dependencies(MediaCoreUI swift${module})
	endforeach()
	target_link_options(MediaCoreUI PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")
endif()

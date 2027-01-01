# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(PhotosSwiftUICore)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(PhotosSwiftUICore
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/PhotosSwiftUICore.c

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
		CoreGraphics

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT
		AND TARGET PhotosUIFoundation AND TARGET swiftSwiftUI
		AND TARGET swiftFoundation AND TARGET swiftCoreFoundation
		AND TARGET swiftCoreGraphics AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_SOURCE_DIR}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(PhotosSwiftUICore
		SOURCES
			swift/PhotosSwiftUICore.swift
		MODULES SwiftUI Foundation CoreFoundation CoreGraphics ObjectiveC Darwin
		SUBDIR_MODULES PhotosUIFoundation/PhotosUIFoundation
		MODULE_SUBDIR PhotosSwiftUICore
		FLAGS ${swiftui_flags} -enable-library-evolution
			-Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/shim/module.modulemap"
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/PhotosUIFoundation/shim/module.modulemap"
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap"
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	target_sources(PhotosSwiftUICore PRIVATE ${PhotosSwiftUICore_OBJECT})
	set_property(TARGET PhotosSwiftUICore APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	add_dependencies(PhotosSwiftUICore PhotosUIFoundation)
	target_link_libraries(PhotosSwiftUICore PRIVATE
		PhotosUIFoundation
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
	foreach (module IN ITEMS SwiftUI Foundation CoreFoundation CoreGraphics ObjectiveC Darwin)
		target_link_libraries(PhotosSwiftUICore PRIVATE "$<TARGET_FILE:swift${module}>")
		add_dependencies(PhotosSwiftUICore swift${module})
	endforeach()
	target_link_options(PhotosSwiftUICore PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")
endif()

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(PhotosUIFoundation)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(PhotosUIFoundation
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/PhotosUIFoundation.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
		AppKit
		CoreGraphics
)

target_compile_options(PhotosUIFoundation PRIVATE -fvisibility=hidden -fno-objc-arc)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT
		AND TARGET swiftFoundation AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(PhotosUIFoundation
		SOURCES
			swift/PhotosUIFoundation.swift
		MODULES Foundation ObjectiveC Darwin
		MODULE_SUBDIR PhotosUIFoundation
		FLAGS -enable-library-evolution
			-Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/shim/module.modulemap"
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap"
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	target_sources(PhotosUIFoundation PRIVATE ${PhotosUIFoundation_OBJECT})
	set_property(TARGET PhotosUIFoundation APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(PhotosUIFoundation PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
	foreach (module IN ITEMS Foundation ObjectiveC Darwin)
		target_link_libraries(PhotosUIFoundation PRIVATE "$<TARGET_FILE:swift${module}>")
		add_dependencies(PhotosUIFoundation swift${module})
	endforeach()
endif()

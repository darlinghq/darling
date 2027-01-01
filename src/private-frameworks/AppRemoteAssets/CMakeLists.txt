# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(AppRemoteAssets)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(AppRemoteAssets
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/AppRemoteAssets.c

	DEPENDENCIES
		system
		objc
		Foundation
		CoreGraphics

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET UniformTypeIdentifiers AND TARGET swiftFoundation AND TARGET swiftCoreGraphics AND TARGET swiftUniformTypeIdentifiers)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(AppRemoteAssets
		SOURCES
			swift/Models.swift
			swift/PaginationAndSearch.swift
			swift/ServicesAndDownload.swift
		MODULES Foundation CoreGraphics UniformTypeIdentifiers
		MODULE_SUBDIR AppRemoteAssets
		FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap")
	target_sources(AppRemoteAssets PRIVATE ${AppRemoteAssets_OBJECT})
	set_property(TARGET AppRemoteAssets APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(AppRemoteAssets PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib"
		"$<TARGET_FILE:swiftFoundation>"
		"$<TARGET_FILE:swiftCoreGraphics>"
		"$<TARGET_FILE:swiftUniformTypeIdentifiers>")
	add_dependencies(AppRemoteAssets swiftFoundation swiftCoreGraphics swiftUniformTypeIdentifiers)
endif()

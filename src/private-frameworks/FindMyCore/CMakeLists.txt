# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(FindMyCore)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(FindMyCore
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/FindMyCore.c

	DEPENDENCIES
		system
		objc
		Foundation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET FindMyBase AND TARGET swiftos AND TARGET swiftFeatureFlags AND TARGET swiftFoundation)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(FindMyCore
		SOURCES
			swift/FindMyCore.swift
		MODULES FeatureFlags Foundation
		MODULE_SUBDIR FindMyCore
		SUBDIR_MODULES FindMyBase/FindMyBase
		FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap")
	target_sources(FindMyCore PRIVATE ${FindMyCore_OBJECT})
	set_property(TARGET FindMyCore APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(FindMyCore PRIVATE
		"$<TARGET_FILE:FindMyBase>"
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"$<TARGET_FILE:swiftFeatureFlags>"
		"$<TARGET_FILE:swiftFoundation>")
	add_dependencies(FindMyCore FindMyBase swiftFeatureFlags swiftFoundation)
endif()

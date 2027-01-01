# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(MapsUI)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

# This is the framework for Mac Catalyst, the one that Maps links.
add_framework(MapsUI
	IOSSUPPORT
	PRIVATE
	CURRENT_VERSION
	VERSION "A"

	SOURCES
		src/MapsUIFunctions.m
		src/MapsUINames.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
		CoreGraphics
		UIKitCore
		ShareSheet
		UIFoundation
		MapKit_iOSSupport
)

target_include_directories(MapsUI PRIVATE ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include)
target_compile_definitions(MapsUI PRIVATE MAPKIT_UIKIT=1)
target_compile_options(MapsUI PRIVATE -fvisibility=hidden -fno-objc-arc)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(MapsUI
		SOURCES
			swift/MapsUI.swift
		MODULES Foundation
		MODULE_SUBDIR iOSSupport
		FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/shim/module.modulemap)
	target_sources(MapsUI PRIVATE ${MapsUI_OBJECT})
	set_property(TARGET MapsUI APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(MapsUI PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib"
		swiftFoundation)
	add_dependencies(MapsUI swiftFoundation)
endif()

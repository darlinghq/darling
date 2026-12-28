# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(PencilKit)

remove_sdk_framework(PencilKit)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(PencilKit
	VERSION A
	HEADER "include/PencilKit"
)

# macOS has no 32-bit PencilKit, and the Swift object below has the 64-bit slices only.
set(DARLING_LIB_64BIT_ONLY TRUE)

set(PencilKit_SOURCES
	src/NSTextView+PencilKit.m
	src/PKDrawing.m
	src/PKImageRenderer.m
	src/PKInk.m
	src/PKInkingTool.m
	src/PKMetalUtility.m
	src/PKPlatformAppKit.m
	src/PKSpline.c
	src/PKStroke.m
	src/PKStrokePath.m
)

add_framework(PencilKit
	CURRENT_VERSION
	VERSION A

	SOURCES
		${PencilKit_SOURCES}

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit
		CoreGraphics
		Metal
)
# ARC for the Objective-C files only. CMake counts them as C, so a generator expression cannot tell them apart. They use the
# newer ink types without a check, because this library always has them.
set(arc_sources ${PencilKit_SOURCES})
list(FILTER arc_sources INCLUDE REGEX "\\.m$")
set_source_files_properties(${arc_sources} PROPERTIES COMPILE_FLAGS "-fobjc-arc -Wno-unguarded-availability-new")
target_include_directories(PencilKit PRIVATE include)

# The Swift value types are part of the framework itself (as in CloudKit).
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftAppKit)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(PencilKit
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/PencilKit.swift" "${CMAKE_CURRENT_SOURCE_DIR}/src/PKStrokePath.swift"
		MODULES Foundation CoreGraphics AppKit
		FLAGS -enable-library-evolution -import-underlying-module
			-Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap)
	target_sources(PencilKit PRIVATE ${PencilKit_OBJECT})
	set_property(TARGET PencilKit APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(PencilKit PRIVATE "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" swiftFoundation swiftCoreGraphics swiftAppKit)
endif()

# The Mac Catalyst framework of the same name.
if (TARGET UIKit)
	add_subdirectory(iOSSupport)
endif()

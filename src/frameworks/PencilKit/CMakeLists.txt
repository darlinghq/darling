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

# macOS has no 32-bit PencilKit.
set(DARLING_LIB_64BIT_ONLY TRUE)

set(PencilKit_SOURCES
	src/NSTextView+PencilKit.m
	src/PKDrawing.m
	src/PKImageRenderer.m
	src/PKInk.m
	src/PKInkingTool.m
	src/PKMetalUtility.m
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

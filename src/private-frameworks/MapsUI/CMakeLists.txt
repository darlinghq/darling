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

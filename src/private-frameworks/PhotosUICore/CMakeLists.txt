# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(PhotosUICore)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

# This is the framework for Mac Catalyst, the one that Journal links. The one that Photos links is missing.
add_framework(PhotosUICore
	IOSSUPPORT
	CURRENT_VERSION
	PRIVATE
	TARGET_NAME PhotosUICore_iOSSupport
	VERSION "A"

	SOURCES
		src/PhotosUICore.m

	DEPENDENCIES
		system
		objc
		Foundation
		UIKitCore
		MapKit_iOSSupport
)

target_include_directories(PhotosUICore_iOSSupport PRIVATE ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include)
target_compile_definitions(PhotosUICore_iOSSupport PRIVATE MAPKIT_UIKIT=1)
target_compile_options(PhotosUICore_iOSSupport PRIVATE -fvisibility=hidden -fno-objc-arc)

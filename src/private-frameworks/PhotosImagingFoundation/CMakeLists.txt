# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(PhotosImagingFoundation)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(PhotosImagingFoundation
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/PhotosImagingFoundation.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreGraphics
)

target_compile_options(PhotosImagingFoundation PRIVATE -fvisibility=hidden -fno-objc-arc)

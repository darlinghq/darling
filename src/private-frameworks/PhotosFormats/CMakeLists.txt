# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(PhotosFormats)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(PhotosFormats
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/PFFunctions.m
		src/PhotosFormats.m

	DEPENDENCIES
		system
		objc
		Foundation
		UniformTypeIdentifiers
)

target_compile_options(PhotosFormats PRIVATE -fvisibility=hidden -fno-objc-arc)

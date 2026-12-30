# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(PhotoLibraryServicesCore)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(PhotoLibraryServicesCore
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/PhotoLibraryServicesCore.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
)

target_compile_options(PhotoLibraryServicesCore PRIVATE -fvisibility=hidden -fno-objc-arc)

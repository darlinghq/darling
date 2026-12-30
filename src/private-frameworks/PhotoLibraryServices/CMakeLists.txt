# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(PhotoLibraryServices)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(PhotoLibraryServices
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/PhotoLibraryServices.m

	DEPENDENCIES
		system
		objc
		Foundation
		Accounts
		CoreData
)

target_compile_options(PhotoLibraryServices PRIVATE -fvisibility=hidden -fno-objc-arc)

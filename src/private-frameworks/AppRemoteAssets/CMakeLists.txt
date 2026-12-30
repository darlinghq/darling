# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(AppRemoteAssets)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(AppRemoteAssets
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/AppRemoteAssets.c

	DEPENDENCIES
		system
		objc
		Foundation
		CoreGraphics

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

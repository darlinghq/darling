# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(FMIPCore)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(FMIPCore
	PRIVATE
	CURRENT_VERSION
	VERSION "A"

	SOURCES
		src/FMIPCore.c

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
		CoreGraphics
		CoreLocation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

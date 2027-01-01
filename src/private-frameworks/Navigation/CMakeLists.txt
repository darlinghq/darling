# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(Navigation)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(Navigation
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/MNClasses.m
		src/MNConstants.m
		src/MNFunctions.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreLocation
		GeoServices
)

target_compile_options(Navigation PRIVATE -fvisibility=hidden -fno-objc-arc)

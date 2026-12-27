# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(GeoServices)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(GeoServices
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/GEOClasses.m
		src/GEOConstants.m
		src/GEOFunctions.m
		src/GEOStubs.m

	DEPENDENCIES
		system
		objc
		Foundation
		ProtocolBuffer
)

target_compile_options(GeoServices PRIVATE -fvisibility=hidden -fno-objc-arc)

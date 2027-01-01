# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(GeoAnalytics)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(GeoAnalytics
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/GeoAnalyticsClasses.m
		src/GeoAnalytics.m

	DEPENDENCIES
		system
		objc
		Foundation
		GeoServices
		ProtocolBuffer
)

target_compile_options(GeoAnalytics PRIVATE -fvisibility=hidden -fno-objc-arc)

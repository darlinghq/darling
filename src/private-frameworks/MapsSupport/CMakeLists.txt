# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(MapsSupport)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(MapsSupport
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/MapsSupportClasses.m
		src/MapsSupport.m

	DEPENDENCIES
		system
		objc
		Foundation
		ProtocolBuffer
)

target_compile_options(MapsSupport PRIVATE -fvisibility=hidden -fno-objc-arc)

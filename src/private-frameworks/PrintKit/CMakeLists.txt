# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(PrintKit)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(PrintKit
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/PrintKit.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_compile_options(PrintKit PRIVATE -fvisibility=hidden -fno-objc-arc)

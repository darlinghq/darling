# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lê Đình Quốc Hưng (@bobbyshop-vui)

project(USDKit)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(USDKit
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/USDKit.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_compile_options(USDKit PRIVATE -fvisibility=hidden -fno-objc-arc)

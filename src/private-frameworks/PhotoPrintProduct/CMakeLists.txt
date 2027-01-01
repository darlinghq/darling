# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(PhotoPrintProduct)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(PhotoPrintProduct
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/PhotoPrintProduct.m

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit
		UXKit
)

target_compile_options(PhotoPrintProduct PRIVATE -fvisibility=hidden -fno-objc-arc)

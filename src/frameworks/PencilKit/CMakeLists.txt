# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(PencilKit)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

# macOS has no 32-bit PencilKit.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(PencilKit
	CURRENT_VERSION
	VERSION A

	SOURCES
		src/NSTextView+PencilKit.m
		src/PKMetalUtility.m

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit
		Metal
)
target_compile_options(PencilKit PRIVATE -fobjc-arc)

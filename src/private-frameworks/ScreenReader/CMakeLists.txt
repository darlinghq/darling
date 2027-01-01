# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(ScreenReader)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(ScreenReader
	CURRENT_VERSION
	PRIVATE
	# libScreenReader has the target ScreenReader.
	TARGET_NAME ScreenReaderFramework
	VERSION "A"

	SOURCES
		src/ScreenReader.m

	DEPENDENCIES
		system
		objc
		CoreGraphics
		Foundation
)

target_compile_options(ScreenReaderFramework PRIVATE -fvisibility=hidden -fno-objc-arc)

add_subdirectory(BrailleTranslation)
add_subdirectory(ScreenReaderOutput)

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(MobileTimerUI)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(MobileTimerUI
	IOSSUPPORT
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/MobileTimerUI.m

	DEPENDENCIES
		system
		objc
		Foundation
		UIKitCore
		CoreGraphics
)

target_compile_options(MobileTimerUI PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(MobileTimerUI PRIVATE ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include)

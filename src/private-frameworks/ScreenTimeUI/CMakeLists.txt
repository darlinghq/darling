# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(ScreenTimeUI)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(ScreenTimeUI
	IOSSUPPORT
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/ScreenTimeUI.m

	DEPENDENCIES
		system
		objc
		Foundation
		UIKitCore
)

target_include_directories(ScreenTimeUI PRIVATE ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include)
target_compile_options(ScreenTimeUI PRIVATE -fvisibility=hidden -fno-objc-arc)

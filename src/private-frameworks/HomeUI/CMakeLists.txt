# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(HomeUI)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(HomeUI
	IOSSUPPORT
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/HomeUI.m

	DEPENDENCIES
		system
		objc
		Foundation
		UIKitCore
		OnBoardingKit_iOSSupport
		Home
		CoreGraphics
)

target_compile_options(HomeUI PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(HomeUI PRIVATE ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include)

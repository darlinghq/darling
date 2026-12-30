# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(NetAppsUtilitiesUI)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(NetAppsUtilitiesUI
	IOSSUPPORT
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/NetAppsUtilitiesUI.m

	DEPENDENCIES
		system
		objc
		Foundation
		UIKitCore
)

target_compile_options(NetAppsUtilitiesUI PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(NetAppsUtilitiesUI PRIVATE ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include)

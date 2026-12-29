# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(NewsServicesInternal)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(NewsServicesInternal
	IOSSUPPORT
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/NewsServicesInternal.m

	DEPENDENCIES
		system
		objc
		Foundation
		UIKitCore
)

target_compile_options(NewsServicesInternal PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(NewsServicesInternal PRIVATE ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include)

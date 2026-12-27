# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(FinderKit)

remove_sdk_framework(FinderKit
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1828.2.3")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(FinderKit
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/FinderKit"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(FinderKit
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/FinderKit.m

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit
)

target_compile_options(FinderKit PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(FinderKit PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

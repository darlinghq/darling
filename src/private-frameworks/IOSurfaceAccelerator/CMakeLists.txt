# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(IOSurfaceAccelerator)

remove_sdk_framework(IOSurfaceAccelerator
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(IOSurfaceAccelerator
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/IOSurfaceAccelerator.c

	DEPENDENCIES
		system
		CoreFoundation
)

target_compile_options(IOSurfaceAccelerator PRIVATE -fvisibility=hidden)

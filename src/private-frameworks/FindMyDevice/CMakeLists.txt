# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(FindMyDevice)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(FindMyDevice
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/FindMyDevice.m

	DEPENDENCIES
		system
		objc
		Foundation
)

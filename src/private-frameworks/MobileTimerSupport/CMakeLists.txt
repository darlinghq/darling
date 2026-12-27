# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(MobileTimerSupport)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(MobileTimerSupport
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/MobileTimerSupport.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_compile_options(MobileTimerSupport PRIVATE -fvisibility=hidden -fno-objc-arc)

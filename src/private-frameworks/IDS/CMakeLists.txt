# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(IDS)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(IDS
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/IDSClasses.m
		src/IDSDestination.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
		CorePhoneNumbers
)

target_compile_options(IDS PRIVATE -fvisibility=hidden -fno-objc-arc)

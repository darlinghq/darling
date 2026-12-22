# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(perfdata)

set(DYLIB_COMPAT_VERSION "0.0.0")
set(DYLIB_CURRENT_VERSION "122.0.0")

set(FRAMEWORK_VERSION "A")

# The names come from 64-bit SDK stubs, and the runtime they call is 64-bit only.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(perfdata
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/Functions1.c
		src/Functions2.c
		src/Classes.m

	DEPENDENCIES
		system
		darlingstubs
		objc
		Foundation
)

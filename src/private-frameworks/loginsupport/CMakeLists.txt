# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(loginsupport)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "264.1.2")

set(FRAMEWORK_VERSION "A")

# The names come from 64-bit SDK stubs, and the runtime they call is 64-bit only.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(loginsupport
	CURRENT_VERSION
	PRIVATE
	PARENT "login"
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/Functions.c
		src/Data.c

	DEPENDENCIES
		system
		darlingstubs
		CoreFoundation
)

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(CoreOCModules)

remove_sdk_framework(CoreOCModules
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(CoreOCModules
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/CoreOCModules.c

	DEPENDENCIES
		system
)

target_compile_options(CoreOCModules PRIVATE -fvisibility=hidden)

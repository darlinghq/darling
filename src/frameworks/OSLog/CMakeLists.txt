# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel

remove_sdk_framework(OSLog)
generate_sdk_framework(OSLog VERSION A HEADER "include/OSLog")

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(OSLog
	CURRENT_VERSION
	VERSION A
	SOURCES
		src/OSLogStore.m
	DEPENDENCIES
		system
		objc
		Foundation
)
target_include_directories(OSLog PRIVATE include)

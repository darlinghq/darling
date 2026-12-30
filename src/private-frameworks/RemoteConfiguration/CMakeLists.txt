# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(RemoteConfiguration)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(RemoteConfiguration
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/RemoteConfiguration.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_include_directories(RemoteConfiguration PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_options(RemoteConfiguration PRIVATE -fvisibility=hidden -fno-objc-arc)

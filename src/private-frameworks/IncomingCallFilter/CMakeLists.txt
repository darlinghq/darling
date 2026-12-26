# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(IncomingCallFilter)

remove_sdk_framework(IncomingCallFilter
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "800.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(IncomingCallFilter
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/IncomingCallFilter"
	PRIVATE
)

add_framework(IncomingCallFilter
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/IncomingCallFilter.m

	DEPENDENCIES
		system
		objc
		Foundation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(IncomingCallFilter PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(IncomingCallFilter PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

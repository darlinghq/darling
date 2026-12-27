# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(SearchFoundation)

remove_sdk_framework(SearchFoundation
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(SearchFoundation
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/SearchFoundation"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(SearchFoundation
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/SearchFoundation.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_compile_options(SearchFoundation PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(SearchFoundation PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

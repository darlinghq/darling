# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(ktrace)

remove_sdk_framework(ktrace
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "676.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(ktrace
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/ktrace"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(ktrace
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/ktrace.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_compile_options(ktrace PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(ktrace PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

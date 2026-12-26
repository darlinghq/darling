# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(Montreal)

remove_sdk_framework(Montreal
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "178.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(Montreal
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/Montreal"
	PRIVATE
)

# 64-bit-only clean-room stub (GUESS: no 32-bit slice required).
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(Montreal
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/Montreal.c

	DEPENDENCIES
		system
		CoreFoundation
)

target_compile_options(Montreal PRIVATE -std=c11 -fvisibility=hidden)
target_include_directories(Montreal PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

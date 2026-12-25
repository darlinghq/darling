# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(TailspinSymbolication)

remove_sdk_framework(TailspinSymbolication
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "250.2.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(TailspinSymbolication
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/TailspinSymbolication"
	PRIVATE
)

add_framework(TailspinSymbolication
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/TailspinSymbolication.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_include_directories(TailspinSymbolication PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_options(TailspinSymbolication PRIVATE -fvisibility=hidden)

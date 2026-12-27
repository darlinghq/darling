# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(InertiaCam)

remove_sdk_framework(InertiaCam
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(InertiaCam
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/InertiaCam"
	PRIVATE
)

add_framework(InertiaCam
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/InertiaCam.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_compile_options(InertiaCam PRIVATE -fvisibility=hidden)
target_include_directories(InertiaCam PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(SidecarCore)

remove_sdk_framework(SidecarCore
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "384.1.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(SidecarCore
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/SidecarCore"
	PRIVATE
)

add_framework(SidecarCore
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/SidecarCore.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_compile_options(SidecarCore PRIVATE -fvisibility=hidden)
target_include_directories(SidecarCore PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

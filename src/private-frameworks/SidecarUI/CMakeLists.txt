# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(SidecarUI)

remove_sdk_framework(SidecarUI
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "384.1.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(SidecarUI
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/SidecarUI"
	PRIVATE
)

add_framework(SidecarUI
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/SidecarUI.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
		AppKit
)

target_compile_options(SidecarUI PRIVATE -fno-objc-arc -fvisibility=hidden)
target_include_directories(SidecarUI PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

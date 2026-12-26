# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(LocalAuthenticationUI)

remove_sdk_framework(LocalAuthenticationUI
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "2005.160.7")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(LocalAuthenticationUI
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/LocalAuthenticationUI"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(LocalAuthenticationUI
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/LocalAuthenticationUI.m

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit
		QuartzCore
		ViewBridge

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(LocalAuthenticationUI PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(LocalAuthenticationUI PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

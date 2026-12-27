# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(AppleMediaServicesUI)

remove_sdk_framework(AppleMediaServicesUI
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(AppleMediaServicesUI
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AppleMediaServicesUI"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(AppleMediaServicesUI
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/AppleMediaServicesUI.m

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(AppleMediaServicesUI PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(AppleMediaServicesUI PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

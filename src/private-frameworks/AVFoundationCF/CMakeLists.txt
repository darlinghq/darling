# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(AVFoundationCF)

remove_sdk_framework(AVFoundationCF
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(AVFoundationCF
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AVFoundationCF"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(AVFoundationCF
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/AVFoundationCF.m

	DEPENDENCIES
		system
		objc
		Foundation
		MediaToolbox
		QuartzCore

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(AVFoundationCF PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(AVFoundationCF PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

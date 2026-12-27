# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(MarkupUI)

remove_sdk_framework(MarkupUI
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(MarkupUI
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/MarkupUI"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(MarkupUI
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/MarkupUI.m

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit
		PDFKit
		ImageKit

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(MarkupUI PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(MarkupUI PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/include"
	"${CMAKE_SOURCE_DIR}/src/frameworks/PDFKit/include"
	"${CMAKE_SOURCE_DIR}/src/frameworks/Quartz/ImageKit/include"
)

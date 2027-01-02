# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(AnnotationKit)

remove_sdk_framework(AnnotationKit
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(AnnotationKit
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AnnotationKit"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(AnnotationKit
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/AnnotationKit.m
		src/AKController.m
		src/AKMarkup.m
		src/AKToolbar.m

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(AnnotationKit PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(AnnotationKit PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/include"
)

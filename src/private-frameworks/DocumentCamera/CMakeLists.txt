# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(DocumentCamera)

remove_sdk_framework(DocumentCamera
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(DocumentCamera
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/DocumentCamera"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(DocumentCamera
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/DocumentCamera.m
		src/orientation.c

	DEPENDENCIES
		system
		objc
		Foundation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(DocumentCamera PRIVATE -fno-objc-arc -fvisibility=hidden)
target_include_directories(DocumentCamera PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

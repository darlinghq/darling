# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(MediaStream)

remove_sdk_framework(MediaStream
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "860.0.170")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(MediaStream
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/MediaStream"
	PRIVATE
)

add_framework(MediaStream
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/MediaStream.m

	DEPENDENCIES
		system
		objc
		Foundation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(MediaStream PRIVATE -fno-objc-arc -fvisibility=hidden)
target_include_directories(MediaStream PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

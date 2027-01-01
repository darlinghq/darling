# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(MediaPlaybackCore)

remove_sdk_framework(MediaPlaybackCore
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(MediaPlaybackCore
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/MediaPlaybackCore"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(MediaPlaybackCore
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/MediaPlaybackCore.m

	DEPENDENCIES
		system
		objc
		Foundation
		MediaPlayer

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(MediaPlaybackCore PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(MediaPlaybackCore PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

add_subdirectory(iOSSupport)

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(iTunesCloud)

remove_sdk_framework(iTunesCloud
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(iTunesCloud
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/iTunesCloud"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(iTunesCloud
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/iTunesCloud.m

	DEPENDENCIES
		system
		objc
		Foundation
		ProtocolBuffer

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(iTunesCloud PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(iTunesCloud PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

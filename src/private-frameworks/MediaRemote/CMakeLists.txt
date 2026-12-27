# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(MediaRemote)

remove_sdk_framework(MediaRemote
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(MediaRemote
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/MediaRemote"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(MediaRemote
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/MediaRemote.m

	DEPENDENCIES
		system
		objc
		Foundation
		MediaServices
		ProtocolBuffer

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(MediaRemote PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(MediaRemote PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/MediaServices/include"
)

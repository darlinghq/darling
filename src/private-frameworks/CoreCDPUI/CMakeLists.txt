# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(CoreCDPUI)

remove_sdk_framework(CoreCDPUI
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CoreCDPUI
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/CoreCDPUI"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(CoreCDPUI
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/CoreCDPUI.m

	DEPENDENCIES
		system
		objc
		Foundation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(CoreCDPUI PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(CoreCDPUI PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(GameCenterFoundation)

remove_sdk_framework(GameCenterFoundation
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(GameCenterFoundation
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/GameCenterFoundation"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(GameCenterFoundation
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/GameCenterFoundation.m

	DEPENDENCIES
		system
		objc
		Foundation
		GameKit

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(GameCenterFoundation PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(GameCenterFoundation PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

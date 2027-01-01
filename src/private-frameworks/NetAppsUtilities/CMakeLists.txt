# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(NetAppsUtilities)

remove_sdk_framework(NetAppsUtilities
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(NetAppsUtilities
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/NetAppsUtilities"
	PRIVATE
)

add_framework(NetAppsUtilities
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/NAScheduler.m
		src/NAFuture.m
		src/NetAppsUtilities.m
		src/NSMutableArray+NAAdditions.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_compile_options(NetAppsUtilities PRIVATE -fblocks -fvisibility=hidden)
target_include_directories(NetAppsUtilities PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

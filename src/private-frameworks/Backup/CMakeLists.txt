# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(Backup)

remove_sdk_framework(Backup
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(Backup
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/Backup"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(Backup
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/Backup.m

	DEPENDENCIES
		system
		objc
		Foundation
		QuartzCore

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(Backup PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(Backup PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

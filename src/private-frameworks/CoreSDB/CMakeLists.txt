# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(CoreSDB)

remove_sdk_framework(CoreSDB
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "800.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CoreSDB
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/CoreSDB"
	PRIVATE
)

add_framework(CoreSDB
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/CoreSDB.c

	DEPENDENCIES
		system
		CoreFoundation
)

target_compile_options(CoreSDB PRIVATE -std=c11 -fvisibility=hidden)
target_include_directories(CoreSDB PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

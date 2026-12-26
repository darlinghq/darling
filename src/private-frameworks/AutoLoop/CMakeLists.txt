# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(AutoLoop)

remove_sdk_framework(AutoLoop
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(AutoLoop
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AutoLoop"
	PRIVATE
)

add_framework(AutoLoop
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/AutoLoop.c

	DEPENDENCIES
		system
		CoreFoundation
)

target_include_directories(AutoLoop PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/include"
)

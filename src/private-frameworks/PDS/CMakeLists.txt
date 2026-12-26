# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(PDS)

remove_sdk_framework(PDS
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(PDS
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/PDS"
	PRIVATE
)

add_framework(PDS
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/PDS.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
)

target_compile_options(PDS PRIVATE -fno-objc-arc -fvisibility=hidden)
target_include_directories(PDS PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

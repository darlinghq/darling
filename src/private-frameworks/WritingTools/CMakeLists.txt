# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(WritingTools)

remove_sdk_framework(WritingTools
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(WritingTools
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/WritingTools"
	PRIVATE
)

add_framework(WritingTools
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/WritingTools.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
)

target_compile_options(WritingTools PRIVATE -fno-objc-arc -fvisibility=hidden)
target_include_directories(WritingTools PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

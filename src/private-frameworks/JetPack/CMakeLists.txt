# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(JetPack)

remove_sdk_framework(JetPack
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(JetPack
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/JetPack"
	PRIVATE
)

add_framework(JetPack
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/JetPack.m
		src/JetPackStubs.c

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
)

target_include_directories(JetPack PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_options(JetPack PRIVATE -fvisibility=hidden)
set_source_files_properties(src/JetPack.m PROPERTIES COMPILE_OPTIONS "-fno-objc-arc")

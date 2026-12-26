# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(ChunkingLibrary)

remove_sdk_framework(ChunkingLibrary
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "2300.104.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(ChunkingLibrary
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/ChunkingLibrary"
	PRIVATE
)

add_framework(ChunkingLibrary
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/ChunkingLibrary.c

	DEPENDENCIES
		system
		CoreFoundation
)

target_compile_options(ChunkingLibrary PRIVATE -std=c11 -fvisibility=hidden)
target_include_directories(ChunkingLibrary PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

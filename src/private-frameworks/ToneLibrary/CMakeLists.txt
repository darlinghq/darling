# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(ToneLibrary)

remove_sdk_framework(ToneLibrary
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
# GUESS: bundle version letter is Darling stub packaging convention.
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(ToneLibrary
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/ToneLibrary"
	PRIVATE
)

add_framework(ToneLibrary
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/ToneLibrary.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
)
target_include_directories(ToneLibrary PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_options(ToneLibrary PRIVATE -fno-objc-arc)

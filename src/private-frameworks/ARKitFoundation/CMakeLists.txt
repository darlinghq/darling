# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(ARKitFoundation)

remove_sdk_framework(ARKitFoundation
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(ARKitFoundation
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/ARKitFoundation"
	PRIVATE
)

add_framework(ARKitFoundation
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/ARKitFoundation.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
)

target_compile_options(ARKitFoundation PRIVATE -fno-objc-arc -fvisibility=hidden)
target_include_directories(ARKitFoundation PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

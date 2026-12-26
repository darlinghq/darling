# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(SymptomShared)

remove_sdk_framework(SymptomShared
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(SymptomShared
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/SymptomShared"
	PRIVATE
)

add_framework(SymptomShared
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/SymptomShared.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
)

target_include_directories(SymptomShared PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_options(SymptomShared PRIVATE -fvisibility=hidden)

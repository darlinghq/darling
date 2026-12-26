# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(HeroDataClient)

remove_sdk_framework(HeroDataClient
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(HeroDataClient
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/HeroDataClient"
	PRIVATE
)

add_framework(HeroDataClient
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/HeroDataClient.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
		ProtocolBuffer
)

target_include_directories(HeroDataClient PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_options(HeroDataClient PRIVATE -fvisibility=hidden -fno-objc-arc)

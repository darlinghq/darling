# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(SharedWebCredentials)

remove_sdk_framework(SharedWebCredentials
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1001.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(SharedWebCredentials
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/SharedWebCredentials"
	PRIVATE
)

add_framework(SharedWebCredentials
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/SharedWebCredentials.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_compile_options(SharedWebCredentials PRIVATE -fvisibility=hidden)
target_include_directories(SharedWebCredentials PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

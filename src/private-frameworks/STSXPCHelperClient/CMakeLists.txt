# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(STSXPCHelperClient)

remove_sdk_framework(STSXPCHelperClient
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(STSXPCHelperClient
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/STSXPCHelperClient"
	PRIVATE
)

add_framework(STSXPCHelperClient
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/STSXPCHelperClient.m

	DEPENDENCIES
		system
		objc
		Foundation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(STSXPCHelperClient PRIVATE -fno-objc-arc -fvisibility=hidden)
target_include_directories(STSXPCHelperClient PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

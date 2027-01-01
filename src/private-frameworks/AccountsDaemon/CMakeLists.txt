# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(AccountsDaemon)

remove_sdk_framework(AccountsDaemon
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(AccountsDaemon
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AccountsDaemon"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(AccountsDaemon
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/AccountsDaemon.m

	DEPENDENCIES
		system
		objc
		Foundation
		Accounts

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(AccountsDaemon PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(AccountsDaemon PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(AccountsUI)

remove_sdk_framework(AccountsUI
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(AccountsUI
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AccountsUI"
	PRIVATE
)

add_framework(AccountsUI
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/AccountsUI.m

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(AccountsUI PRIVATE -fno-objc-arc -fvisibility=hidden)
target_include_directories(AccountsUI PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

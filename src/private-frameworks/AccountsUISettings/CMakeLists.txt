# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(AccountsUISettings)

remove_sdk_framework(AccountsUISettings
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(AccountsUISettings
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AccountsUISettings"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(AccountsUISettings
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/AccountsUISettings.m

	DEPENDENCIES
		system
		objc
		Foundation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(AccountsUISettings PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(AccountsUISettings PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

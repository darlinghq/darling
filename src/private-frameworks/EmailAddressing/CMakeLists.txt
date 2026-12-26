# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(EmailAddressing)

remove_sdk_framework(EmailAddressing
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "3864.255.51")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(EmailAddressing
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/EmailAddressing"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(EmailAddressing
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/EmailAddressing.m

	DEPENDENCIES
		system
		objc
		Foundation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(EmailAddressing PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(EmailAddressing PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

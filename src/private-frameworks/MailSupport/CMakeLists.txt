# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(MailSupport)

remove_sdk_framework(MailSupport
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(MailSupport
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/MailSupport"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(MailSupport
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/MailSupport.m

	DEPENDENCIES
		system
		objc
		Foundation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(MailSupport PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(MailSupport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(MailKit)

remove_sdk_framework(MailKit)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(MailKit
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/MailKit"
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(MailKit
	CURRENT_VERSION
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/MailKit.m

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit
		EmailAddressing

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(MailKit PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(MailKit PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/EmailAddressing/include")

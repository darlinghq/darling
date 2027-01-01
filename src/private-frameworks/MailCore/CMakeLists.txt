# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(MailCore)

remove_sdk_framework(MailCore
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(MailCore
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/MailCore"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(MailCore
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/MailCore.m

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit
		EmailFoundation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(MailCore PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(MailCore PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/EmailFoundation/include"
)

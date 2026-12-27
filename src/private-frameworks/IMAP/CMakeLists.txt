# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(IMAP)

remove_sdk_framework(IMAP
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(IMAP
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/IMAP"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(IMAP
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/IMAP.m

	DEPENDENCIES
		system
		objc
		Foundation
		MailCore

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(IMAP PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(IMAP PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/MailCore/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/EmailFoundation/include"
)

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(EmailDaemon)

remove_sdk_framework(EmailDaemon
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(EmailDaemon
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/EmailDaemon"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(EmailDaemon
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/EmailDaemon.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreData
		Email

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(EmailDaemon PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(EmailDaemon PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/Email/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/EmailFoundation/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/AppleAccount/include"
)

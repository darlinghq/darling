# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(Mail)

remove_sdk_framework(Mail
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(Mail
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/Mail"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(Mail
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/Mail.m
		src/MFMailboxLibrary.m

	RESOURCES
		en.lproj/MailFramework.strings ${CMAKE_CURRENT_SOURCE_DIR}/resources/en.lproj/MailFramework.strings

	DEPENDENCIES
		system
		objc
		Foundation
		Email
		EmailDaemon
		MailCore

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(Mail PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(Mail PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/MailCore/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/EmailDaemon/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/Email/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/EmailFoundation/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/AppleAccount/include"
)

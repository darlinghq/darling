# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(MailUI)

remove_sdk_framework(MailUI
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(MailUI
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/MailUI"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(MailUI
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/MailUI.m

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit
		MailSupport
		OnBoardingKit

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(MailUI PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(MailUI PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/MailSupport/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/OnBoardingKit/include"
)

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(EmailCore)

remove_sdk_framework(EmailCore
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(EmailCore
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/EmailCore"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(EmailCore
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/EmailCore.m

	DEPENDENCIES
		system
		objc
		Foundation
		EmailFoundation
		EmailAddressing

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(EmailCore PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(EmailCore PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/EmailFoundation/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/EmailAddressing/include"
)

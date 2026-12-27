# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(CalendarUIKit)

remove_sdk_framework(CalendarUIKit
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CalendarUIKit
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/CalendarUIKit"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(CalendarUIKit
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/CalendarUIKit.m

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit
		CalendarFoundation
		IconServices

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(CalendarUIKit PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(CalendarUIKit PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/CalendarFoundation/include"
)

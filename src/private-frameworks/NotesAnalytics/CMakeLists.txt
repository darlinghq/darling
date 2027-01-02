# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(NotesAnalytics)

remove_sdk_framework(NotesAnalytics
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(NotesAnalytics
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/NotesAnalytics"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(NotesAnalytics
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/NotesAnalytics.m

	RESOURCES
		Info.plist Info.plist

	DEPENDENCIES
		system
		objc
		Foundation
)

target_compile_options(NotesAnalytics PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(NotesAnalytics PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(NotesHTML)

remove_sdk_framework(NotesHTML
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(NotesHTML
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/NotesHTML"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(NotesHTML
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/NotesHTML.m

	RESOURCES
		Info.plist Info.plist

	DEPENDENCIES
		system
		objc
		Foundation
		CoreData
)

target_compile_options(NotesHTML PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(NotesHTML PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

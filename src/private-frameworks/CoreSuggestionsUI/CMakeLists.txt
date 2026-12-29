# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(CoreSuggestionsUI)

remove_sdk_framework(CoreSuggestionsUI
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CoreSuggestionsUI
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/CoreSuggestionsUI"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(CoreSuggestionsUI
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/CoreSuggestionsUI.m

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(CoreSuggestionsUI PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(CoreSuggestionsUI PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

add_subdirectory(iOSSupport)

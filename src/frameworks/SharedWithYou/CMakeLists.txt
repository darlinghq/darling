# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(SharedWithYou)

remove_sdk_framework(SharedWithYou)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(SharedWithYou
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/SharedWithYou"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(SharedWithYou
	CURRENT_VERSION
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/SWAttributionView.m
		src/SWCollaborationView.m
		src/SWHighlight.m
		src/SWHighlightCenter.m
		src/SWHighlightChangeEvent.m
		src/_SWCollaborationButtonView.m
		src/_SWCollaborationToolbarItem.m

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit
		UniformTypeIdentifiers
)
target_include_directories(SharedWithYou PRIVATE include)
target_compile_options(SharedWithYou PRIVATE -fobjc-arc)

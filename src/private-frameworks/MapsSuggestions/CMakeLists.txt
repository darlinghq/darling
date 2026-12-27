# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(MapsSuggestions)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(MapsSuggestions
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/MapsSuggestionsFunctions.m
		src/MapsSuggestionsNames.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreLocation
)

target_compile_options(MapsSuggestions PRIVATE -fvisibility=hidden -fno-objc-arc)

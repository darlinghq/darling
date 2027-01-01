# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(PassKitCore)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(PassKitCore
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/PKPrivate.m
		src/PassKitCore.m

	DEPENDENCIES
		system
		objc
		Foundation
)

# The classes are declared in the public header of PassKit, which imports UIKit. Nothing of UIKit is linked.
target_include_directories(PassKitCore PRIVATE
	${CMAKE_SOURCE_DIR}/src/frameworks/PassKit/include
	${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include)
target_compile_options(PassKitCore PRIVATE -fobjc-arc)

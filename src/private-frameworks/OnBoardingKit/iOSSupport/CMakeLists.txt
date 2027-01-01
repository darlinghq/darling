# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

# The Mac Catalyst OnBoardingKit. Its classes are on UIKit, those of the macOS framework on AppKit, so nothing is shared.
# A Mac Catalyst process looks in /System/iOSSupport first and then never sees the macOS framework. This one has only the
# classes that applications import.
add_framework(OnBoardingKit
	IOSSUPPORT
	PRIVATE
	TARGET_NAME OnBoardingKit_iOSSupport
	CURRENT_VERSION
	VERSION A

	SOURCES
		OnBoardingKit.m

	DEPENDENCIES
		UIKitCore
		system
		objc
		Foundation
		CoreGraphics
)
set_source_files_properties(OnBoardingKit.m PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
target_include_directories(OnBoardingKit_iOSSupport PRIVATE ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include)

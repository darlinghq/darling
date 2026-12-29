# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

# The Mac Catalyst AppleMediaServicesUI. Its views are on UIKit, those of the macOS framework on AppKit, so nothing is shared.
# A Mac Catalyst process looks in /System/iOSSupport first and then never sees the macOS framework. This one has only the
# classes that applications import.
add_framework(AppleMediaServicesUI
	IOSSUPPORT
	PRIVATE
	TARGET_NAME AppleMediaServicesUI_iOSSupport
	CURRENT_VERSION
	VERSION A

	SOURCES
		AppleMediaServicesUI.m

	DEPENDENCIES
		UIKitCore
		system
		objc
		Foundation
)
target_compile_options(AppleMediaServicesUI_iOSSupport PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(AppleMediaServicesUI_iOSSupport PRIVATE ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include)

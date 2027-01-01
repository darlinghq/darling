# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

# The Mac Catalyst MediaPlaybackCore: the source of the macOS framework, which has no views, on the Mac Catalyst
# MediaPlayer. A Mac Catalyst process looks in /System/iOSSupport first and then never sees the macOS framework.
add_framework(MediaPlaybackCore
	IOSSUPPORT
	PRIVATE
	TARGET_NAME MediaPlaybackCore_iOSSupport
	CURRENT_VERSION
	VERSION A

	SOURCES
		${PROJECT_SOURCE_DIR}/src/MediaPlaybackCore.m

	DEPENDENCIES
		system
		objc
		Foundation
		MediaPlayer_iOSSupport
)
target_compile_options(MediaPlaybackCore_iOSSupport PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(MediaPlaybackCore_iOSSupport PRIVATE ${PROJECT_SOURCE_DIR}/include)

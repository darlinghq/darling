# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(VoiceMemos)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(VoiceMemos
	IOSSUPPORT
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/RCTimeRange.m
		src/VoiceMemos.m

	DEPENDENCIES
		system
		objc
		Foundation
		AVFAudio
		AVFoundation
		CoreData
		CoreMedia
		Intents
		QuartzCore
)

target_compile_options(VoiceMemos PRIVATE -fvisibility=hidden -fno-objc-arc)

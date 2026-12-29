# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel

project(OSAnalytics)

remove_sdk_framework(OSAnalytics PRIVATE)
set(DYLIB_COMPAT_VERSION "1.0.0")

generate_sdk_framework(OSAnalytics
	VERSION A
	HEADER "include/OSAnalytics"
	PRIVATE
)

add_framework(OSAnalytics
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION A

	SOURCES
		src/OSALegacyXform.m
		src/OSALog.m
		src/OSASystemConfiguration.m

	DEPENDENCIES
		system
		objc
		Foundation
)

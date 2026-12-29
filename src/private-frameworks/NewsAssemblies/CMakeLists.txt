# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

# Mac Catalyst frameworks of which only Objective-C assembly classes are known, one source file each.
project(NewsAssemblies)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

foreach (name IN ITEMS NewsAds NewsAnalytics NewsEngagement NewsPersonalization NewsSubscription)
	add_framework(${name}
		CURRENT_VERSION
		PRIVATE
		IOSSUPPORT
		VERSION "A"

		SOURCES
			src/${name}.m

		DEPENDENCIES
			system
			objc
			Foundation
	)
	target_compile_options(${name} PRIVATE -fvisibility=hidden -fno-objc-arc)
endforeach()

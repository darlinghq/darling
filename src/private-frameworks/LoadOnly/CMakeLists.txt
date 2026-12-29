# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

# Libraries that programs link but use nothing from: they only have to exist and load.
project(LoadOnly)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

foreach (name IN ITEMS AppStoreDaemon NewsDaemon ProactiveEventTracker ShareKit TVAppServices)
	add_framework(${name}
		CURRENT_VERSION
		PRIVATE
		VERSION "A"

		SOURCES
			src/LoadOnly.c

		DEPENDENCIES
			system
	)
endforeach()

# Mac Catalyst
foreach (name IN ITEMS ManagedConfiguration NewsKit NewsUserEvents SilexVideo SilexWeb SocialLayer Weather)
	add_framework(${name}
		CURRENT_VERSION
		PRIVATE
		IOSSUPPORT
		VERSION "A"

		SOURCES
			src/LoadOnly.c

		DEPENDENCIES
			system
	)
endforeach()

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(Sharing)

remove_sdk_framework(Sharing
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "2094.30.41")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(Sharing
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/Sharing"
	PRIVATE
)

add_framework(Sharing
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/Classes.m
		src/Data.m
		src/Functions1.c
		src/Functions2.c
		src/SwiftData1.c
		src/SwiftData2.c
		src/SwiftData3.c
		src/SwiftData4.c
		src/SwiftData5.c
		src/SwiftData6.c
		src/SwiftFuncs1.c
		src/SwiftFuncs2.c
		src/SwiftFuncs3.c
		src/SwiftFuncs4.c
		src/SwiftFuncs5.c
		src/SwiftFuncs6.c
		src/SwiftFuncs7.c

	DEPENDENCIES
		system
		objc
		Foundation
)

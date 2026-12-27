# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(CalDAV)

remove_sdk_framework(CalDAV
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CalDAV
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/CalDAV"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(CalDAV
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/CalDAV.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreDAV

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(CalDAV PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(CalDAV PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/CoreDAV/include"
)

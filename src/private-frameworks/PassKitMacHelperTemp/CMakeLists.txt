# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(PassKitMacHelperTemp)

remove_sdk_framework(PassKitMacHelperTemp
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(PassKitMacHelperTemp
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/PassKitMacHelperTemp"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(PassKitMacHelperTemp
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/PassKitMacHelperTemp.m

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit
		ViewBridge

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(PassKitMacHelperTemp PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(PassKitMacHelperTemp PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/ViewBridge/include"
)

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(PassKitUI)

remove_sdk_framework(PassKitUI
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(PassKitUI
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/PassKitUI"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(PassKitUI
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/PassKitUI.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_compile_options(PassKitUI PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(PassKitUI PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

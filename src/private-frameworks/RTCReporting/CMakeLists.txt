# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(RTCReporting)

remove_sdk_framework(RTCReporting
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(RTCReporting
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/RTCReporting"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(RTCReporting
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/RTCReporting.m

	DEPENDENCIES
		system
		objc
		Foundation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(RTCReporting PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(RTCReporting PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

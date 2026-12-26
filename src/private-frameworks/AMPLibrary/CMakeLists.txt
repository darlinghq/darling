# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(AMPLibrary)

remove_sdk_framework(AMPLibrary
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(AMPLibrary
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AMPLibrary"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(AMPLibrary
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/AMPLibrary.m

	DEPENDENCIES
		system
		objc
		Foundation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(AMPLibrary PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(AMPLibrary PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

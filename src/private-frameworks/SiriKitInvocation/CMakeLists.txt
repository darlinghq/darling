# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(SiriKitInvocation)

remove_sdk_framework(SiriKitInvocation
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(SiriKitInvocation
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/SiriKitInvocation"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(SiriKitInvocation
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/SiriKitInvocation.m

	DEPENDENCIES
		system
		objc
		Foundation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(SiriKitInvocation PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(SiriKitInvocation PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

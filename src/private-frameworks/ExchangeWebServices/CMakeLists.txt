# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(ExchangeWebServices)

remove_sdk_framework(ExchangeWebServices
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(ExchangeWebServices
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/ExchangeWebServices"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(ExchangeWebServices
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/ExchangeWebServices.m

	DEPENDENCIES
		system
		objc
		Foundation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(ExchangeWebServices PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(ExchangeWebServices PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

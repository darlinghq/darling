# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(CloudPhotoServices)

remove_sdk_framework(CloudPhotoServices
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "860.0.170")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CloudPhotoServices
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/CloudPhotoServices"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(CloudPhotoServices
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/CloudPhotoServices.m

	DEPENDENCIES
		system
		objc
		Foundation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(CloudPhotoServices PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(CloudPhotoServices PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

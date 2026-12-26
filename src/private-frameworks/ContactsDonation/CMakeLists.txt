# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(ContactsDonation)

remove_sdk_framework(ContactsDonation
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "0.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(ContactsDonation
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/ContactsDonation"
	PRIVATE
)

add_framework(ContactsDonation
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/ContactsDonation.m

	LINK_FLAGS "-Wl,-no_implicit_dylibs"

	DEPENDENCIES
		system
		objc
		Foundation
)

target_compile_options(ContactsDonation PRIVATE -fno-objc-arc -fvisibility=hidden)
target_include_directories(ContactsDonation PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

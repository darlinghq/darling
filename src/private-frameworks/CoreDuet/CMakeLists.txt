# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(CoreDuet)

remove_sdk_framework(CoreDuet
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CoreDuet
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/CoreDuet"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(CoreDuet
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/CoreDuet.m

	DEPENDENCIES
		system
		objc
		Foundation
		CloudKit
		CoreData
		ProtocolBuffer

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(CoreDuet PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(CoreDuet PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

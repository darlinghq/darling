# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(ContactsPersistence)

remove_sdk_framework(ContactsPersistence
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(ContactsPersistence
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/ContactsPersistence"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(ContactsPersistence
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/ContactsPersistence.m

	DEPENDENCIES
		system
		objc
		Foundation
		ContactsFoundation
		CoreData

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(ContactsPersistence PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(ContactsPersistence PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/ContactsFoundation/include"
)

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(CorePhoneNumbers)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(CorePhoneNumbers
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/CFPhoneNumber.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
)

target_compile_options(CorePhoneNumbers PRIVATE -fvisibility=hidden -fno-objc-arc)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(CorePhoneNumbers
		SOURCES
			swift/CorePhoneNumbers.swift
		MODULES Foundation
		MODULE_SUBDIR CorePhoneNumbers
		FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/shim/module.modulemap)
	target_sources(CorePhoneNumbers PRIVATE ${CorePhoneNumbers_OBJECT})
	set_property(TARGET CorePhoneNumbers APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(CorePhoneNumbers PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"$<TARGET_FILE:swiftFoundation>")
	add_dependencies(CorePhoneNumbers swiftFoundation)
endif()

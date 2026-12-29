# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(GeoServices)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(GeoServices
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/GEOClasses.m
		src/GEOConstants.m
		src/GEOFunctions.m
		src/GEOStubs.m

	DEPENDENCIES
		system
		objc
		Foundation
		ProtocolBuffer
)

target_compile_options(GeoServices PRIVATE -fvisibility=hidden -fno-objc-arc)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(GeoServices
		SOURCES
			swift/GeoServices.swift
		MODULES Foundation
		MODULE_SUBDIR GeoServices
		FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/shim/module.modulemap)
	target_sources(GeoServices PRIVATE ${GeoServices_OBJECT})
	set_property(TARGET GeoServices APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(GeoServices PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
	add_dependencies(GeoServices swiftFoundation)
endif()

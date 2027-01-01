# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2027 Darling Developers

project(RemoteConfiguration)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(RemoteConfiguration
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/RemoteConfiguration.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_include_directories(RemoteConfiguration PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_options(RemoteConfiguration PRIVATE -fvisibility=hidden -fno-objc-arc)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(RemoteConfiguration
		SOURCES
			swift/RemoteConfiguration.swift
		MODULES Foundation
		MODULE_SUBDIR RemoteConfiguration
		FLAGS -enable-library-evolution -import-underlying-module
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-I${CMAKE_CURRENT_SOURCE_DIR}/include"
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap"
			-Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/include/module.modulemap")
	target_sources(RemoteConfiguration PRIVATE ${RemoteConfiguration_OBJECT})
	set_property(TARGET RemoteConfiguration APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(RemoteConfiguration PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib"
		"$<TARGET_FILE:swiftFoundation>")
	add_dependencies(RemoteConfiguration swiftFoundation)
endif()

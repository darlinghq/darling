# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2027 Darling Developers

project(TipsCore)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

# The Swift half needs the toolchain; without it the framework has its Objective-C names only.
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation AND TARGET swiftos)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

	add_darling_swift_library(TipsCore
		PRIVATE_FRAMEWORK
		SOURCES src/TipsCore.swift
		FLAGS -Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
			-import-underlying-module
			-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/include/module.modulemap
			-Xcc -I${CMAKE_CURRENT_SOURCE_DIR}/include
		MODULES Foundation os
		LINK_FLAGS -Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift
		NATIVE_SOURCES src/TipsCore.m
		NATIVE_FLAGS -fno-objc-arc
		LIBRARIES Foundation
	)
else()
	add_framework(TipsCore
		CURRENT_VERSION
		PRIVATE
		VERSION "A"

		SOURCES
			src/TipsCore.m

		DEPENDENCIES
			system
			objc
			Foundation
	)

	target_compile_options(TipsCore PRIVATE -fno-objc-arc)
endif()

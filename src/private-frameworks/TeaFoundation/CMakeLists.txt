# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(TeaFoundation)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

# The Swift half needs the toolchain; without it the framework has its Objective-C names only.
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

	add_darling_swift_library(TeaFoundation
		PRIVATE_FRAMEWORK
		SOURCES
			src/Container.swift
			src/Assemblies.swift
			src/Promise.swift
			src/Async.swift
			src/Startup.swift
			src/Lifecycle.swift
			src/Events.swift
			src/Collections.swift
			src/Primitives.swift
			src/StateMachine.swift
			src/Extensions.swift
			src/BinaryCoding.swift
			src/URLRouting.swift
			src/Descriptions.swift
			src/Services.swift
		FLAGS -Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/shim/module.modulemap
		MODULES Foundation Combine os
		LINK_FLAGS -Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift
		NATIVE_SOURCES src/TeaFoundation.m
		NATIVE_FLAGS -fvisibility=hidden -fno-objc-arc
		LIBRARIES Foundation
	)
else()
	add_framework(TeaFoundation
		CURRENT_VERSION
		PRIVATE
		VERSION "A"

		SOURCES
			src/TeaFoundation.m

		DEPENDENCIES
			system
			objc
			Foundation
	)

	target_compile_options(TeaFoundation PRIVATE -fvisibility=hidden -fno-objc-arc)
endif()

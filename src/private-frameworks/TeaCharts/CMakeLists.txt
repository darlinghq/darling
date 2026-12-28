# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(TeaCharts)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

# Every name of this framework is a Swift name.
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

	add_darling_swift_library(TeaCharts
		PRIVATE_FRAMEWORK
		SOURCES src/FrameworkAssembly.swift
		FLAGS -Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/../TeaFoundation/shim/module.modulemap
		MODULES Foundation TeaFoundation
		LINK_FLAGS -Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift
		LIBRARIES Foundation
	)
	# It is imported by its path under /System/iOSSupport.
	darling_iossupport_alias(TeaCharts PRIVATE)
endif()

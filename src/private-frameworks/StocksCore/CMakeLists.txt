# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(StocksCore)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftTeaSettings AND TARGET swiftAppIntents
	AND TARGET swiftCombine AND TARGET swiftos)
	set(DYLIB_COMPAT_VERSION "1.0.0")
	set(DYLIB_CURRENT_VERSION "1.0.0")
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

	add_darling_swift_library(StocksCore
		PRIVATE_FRAMEWORK
		SOURCES
			src/Values.swift
			src/Watchlists.swift
			src/Intents.swift
			src/Settings.swift
		MODULES Foundation os Combine AppIntents TeaSettings
		FLAGS -Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
		LINK_FLAGS "\"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\""
		LIBRARIES Foundation
	)
elseif (NOT SWIFT_TOOLCHAIN_FOUND)
	message(STATUS "Skipping StocksCore.framework: no Swift toolchain")
endif()

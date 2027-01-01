# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(TeaSettings)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
	set(DYLIB_COMPAT_VERSION "1.0.0")
	set(DYLIB_CURRENT_VERSION "1.0.0")
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

	add_darling_swift_library(TeaSettings
		PRIVATE_FRAMEWORK
		SOURCES
			src/Settable.swift
			src/Setting.swift
			src/Configurable.swift
			src/Entries.swift
		MODULES Foundation FeatureFlags
		LINK_FLAGS -Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift
		LIBRARIES Foundation
	)
elseif (NOT SWIFT_TOOLCHAIN_FOUND)
	message(STATUS "Skipping TeaSettings.framework: no Swift toolchain")
endif()

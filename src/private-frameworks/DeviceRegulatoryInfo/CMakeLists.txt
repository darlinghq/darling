# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(DeviceRegulatoryInfo)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
	set(DYLIB_COMPAT_VERSION "0.0.0")
	set(DYLIB_CURRENT_VERSION "1.2.2")
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

	add_darling_swift_library(DeviceRegulatoryInfo
		PRIVATE_FRAMEWORK
		SOURCES src/DeviceRegulatoryInfo.swift
		MODULES Foundation
		LIBRARIES Foundation
	)
elseif (NOT SWIFT_TOOLCHAIN_FOUND)
	message(STATUS "Skipping DeviceRegulatoryInfo.framework: no Swift toolchain")
endif()

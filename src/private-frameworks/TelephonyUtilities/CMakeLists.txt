# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(TelephonyUtilities)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
	set(DYLIB_COMPAT_VERSION "1.0.0")
	set(DYLIB_CURRENT_VERSION "1.0.0")
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

	add_darling_swift_library(TelephonyUtilities
		PRIVATE_FRAMEWORK
		SOURCES src/Recording.swift
		MODULES Foundation
		NATIVE_SOURCES src/TUConstants.m src/TUFunctions.m src/TUStubs.m
		LINK_FLAGS -Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift
		LIBRARIES Foundation CoreFoundation CorePhoneNumbers
	)
elseif (NOT SWIFT_TOOLCHAIN_FOUND)
	message(STATUS "Skipping TelephonyUtilities.framework: no Swift toolchain")
endif()

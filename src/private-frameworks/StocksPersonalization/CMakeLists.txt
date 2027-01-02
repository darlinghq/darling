# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(StocksPersonalization)

set(missing)
foreach(target swiftTeaSettings swiftTeaFoundation)
	if (NOT TARGET ${target})
		list(APPEND missing ${target})
	endif()
endforeach()

if (NOT SWIFT_TOOLCHAIN_FOUND)
	message(STATUS "Skipping StocksPersonalization.framework: no Swift toolchain")
elseif (missing)
	message(STATUS "Skipping StocksPersonalization.framework: missing targets ${missing}")
elseif (BUILD_TARGET_64BIT)
	set(DYLIB_COMPAT_VERSION "1.0.0")
	set(DYLIB_CURRENT_VERSION "1.0.0")
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

	add_darling_swift_library(StocksPersonalization
		PRIVATE_FRAMEWORK
		INSTALL_NAME /System/iOSSupport/System/Library/PrivateFrameworks/StocksPersonalization.framework/Versions/A/StocksPersonalization
		SOURCES src/Personalization.swift
		MODULES Foundation TeaSettings TeaFoundation
		FLAGS -Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/../TeaFoundation/shim/module.modulemap
		LINK_FLAGS "\"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\""
		LIBRARIES Foundation
	)
endif()

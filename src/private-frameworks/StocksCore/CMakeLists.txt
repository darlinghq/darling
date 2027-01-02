# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(StocksCore)

set(missing)
foreach(target swiftTeaSettings swiftTeaFoundation swiftAppIntents swiftCombine swiftos)
	if (NOT TARGET ${target})
		list(APPEND missing ${target})
	endif()
endforeach()

if (NOT SWIFT_TOOLCHAIN_FOUND)
	message(STATUS "Skipping StocksCore.framework: no Swift toolchain")
elseif (missing)
	message(STATUS "Skipping StocksCore.framework: missing targets ${missing}")
elseif (BUILD_TARGET_64BIT)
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
			src/Services.swift
		MODULES Foundation os Combine AppIntents TeaSettings TeaFoundation
		FLAGS -Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/../TeaFoundation/shim/module.modulemap
		LINK_FLAGS "\"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\""
		LIBRARIES Foundation
	)
endif()

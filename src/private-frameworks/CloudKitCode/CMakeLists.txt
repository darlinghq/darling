# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(CloudKitCode)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
	set(DYLIB_COMPAT_VERSION "1.0.0")
	set(DYLIB_CURRENT_VERSION "1.0.0")
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

	# Where the CloudKit overlay is built, "import CloudKit" loads it: order the compile after it.
	set(cloudkitcode_modules Foundation)
	foreach (overlay IN ITEMS CoreLocation CloudKit)
		if (TARGET swift${overlay})
			list(APPEND cloudkitcode_modules ${overlay})
		endif()
	endforeach()

	add_darling_swift_library(CloudKitCode
		PRIVATE_FRAMEWORK
		SOURCES src/CloudKitCode.swift
		MODULES ${cloudkitcode_modules}
		LINK_FLAGS
			-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift
			-Wl,-exported_symbols_list,${CMAKE_CURRENT_SOURCE_DIR}/CloudKitCode.exp
		LIBRARIES CloudKit Foundation
	)
elseif (NOT SWIFT_TOOLCHAIN_FOUND)
	message(STATUS "Skipping CloudKitCode.framework: no Swift toolchain")
endif()

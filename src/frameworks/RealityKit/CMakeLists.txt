# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(RealityKit)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT
		AND TARGET swiftRealityFoundation AND TARGET swiftAppKit
		AND TARGET swiftFoundation AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

	add_darling_swift_object(RealityKit
		SOURCES
			src/ARView.swift
		MODULES
			RealityFoundation
			AppKit
			Foundation
			ObjectiveC
			Darwin
		FLAGS
			-enable-library-evolution
			-define-availability "SwiftStdlib 5.7:macOS 13.0"
			-Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
			-Xfrontend -disable-all-autolinking
			-Xfrontend -disable-force-load-symbols
	)

	add_darling_swift_library(RealityKit
		FRAMEWORK
		OBJECTS
			${RealityKit_OBJECT}
		MODULES
			AppKit
			Foundation
			ObjectiveC
			Darwin
		LIBRARIES
			AppKit
			Foundation
	)

	add_dependencies(swiftRealityKit swiftRealityFoundation)
	target_link_options(swiftRealityKit PRIVATE
		"LINKER:-reexport_library,$<TARGET_FILE:swiftRealityFoundation>"
	)
	target_link_options(swiftRealityKit INTERFACE
		"LINKER:-F,${CMAKE_BINARY_DIR}/src/frameworks/RealityFoundation"
	)

	install(FILES Info.plist
		DESTINATION libexec/darling/System/Library/Frameworks/RealityKit.framework/Versions/A/Resources
	)
	InstallSymlink("Versions/Current/Resources"
		"${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/RealityKit.framework/Resources"
	)
elseif (NOT SWIFT_TOOLCHAIN_FOUND)
	message(STATUS "Skipping RealityKit.framework: no Swift toolchain")
endif()

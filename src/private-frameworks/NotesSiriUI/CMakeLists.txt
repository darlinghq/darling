# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(NotesSiriUI)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT OR NOT TARGET swiftSwiftUI)
	return()
endif()
set(DARLING_SWIFT_STDLIB_MODULES "${CMAKE_SOURCE_DIR}/src/external/swift/stdlib-modules")
set(DARLING_SWIFT_RUNTIME_DIR "${CMAKE_SOURCE_DIR}/src/external/swift")
# What an importer of SwiftUI has to pass the compiler; external/swift keeps it in its own scope.
get_directory_property(swiftui_flags DIRECTORY "${CMAKE_SOURCE_DIR}/src/external/swift" DEFINITION osui_swiftui_test_flags)

add_darling_swift_library(NotesSiriUI
	PRIVATE_FRAMEWORK
	SOURCES
		src/NotesSiriUI.swift
	MODULES
		SwiftUI
		Foundation
		CoreFoundation
		Dispatch
		ObjectiveC
		Darwin
	FLAGS
		-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/external/swift/overlays/shims/overlay-shims.modulemap
		${swiftui_flags}
	LINK_FLAGS
		"\"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\""
	LIBRARIES
		Foundation
)

install(FILES Info.plist
	DESTINATION libexec/darling/System/Library/PrivateFrameworks/NotesSiriUI.framework/Versions/A/Resources
)
InstallSymlink("Versions/Current/Resources"
	"${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/PrivateFrameworks/NotesSiriUI.framework/Resources"
)

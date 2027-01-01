# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(NotesEditor)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT)
	return()
endif()
set(DARLING_SWIFT_STDLIB_MODULES "${CMAKE_SOURCE_DIR}/src/external/swift/stdlib-modules")
set(DARLING_SWIFT_RUNTIME_DIR "${CMAKE_SOURCE_DIR}/src/external/swift")

add_darling_swift_library(NotesEditor
	PRIVATE_FRAMEWORK
	SOURCES
		src/NotesEditor.swift
	MODULES
		NotesShared
		CloudKit
		CoreData
		AppKit
		Foundation
		CoreFoundation
		Dispatch
		ObjectiveC
		Darwin
	FLAGS
		-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/external/swift/overlays/shims/overlay-shims.modulemap
		-import-underlying-module
		-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/include/module.modulemap
		-Xcc -I${CMAKE_CURRENT_SOURCE_DIR}/include
		-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/NotesShared/include/module.modulemap
		-Xcc -I${CMAKE_SOURCE_DIR}/src/private-frameworks/NotesShared/include
	NATIVE_SOURCES
		src/NotesEditor.m
		src/NotesEditorConstants.m
	NATIVE_FLAGS
		-fno-objc-arc
		-fblocks
		-fvisibility=hidden
		-I${CMAKE_CURRENT_SOURCE_DIR}/include
	LINK_FLAGS
		"\"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\""
	LIBRARIES
		CoreFoundation
		Foundation
		AppKit
		CloudKit
)

install(FILES Info.plist
	DESTINATION libexec/darling/System/Library/PrivateFrameworks/NotesEditor.framework/Versions/A/Resources
)
InstallSymlink("Versions/Current/Resources"
	"${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/PrivateFrameworks/NotesEditor.framework/Resources"
)

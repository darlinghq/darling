# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(NotesSupport)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT)
	return()
endif()
set(DARLING_SWIFT_STDLIB_MODULES "${CMAKE_SOURCE_DIR}/src/external/swift/stdlib-modules")
set(DARLING_SWIFT_RUNTIME_DIR "${CMAKE_SOURCE_DIR}/src/external/swift")

add_darling_swift_library(NotesSupport
	PRIVATE_FRAMEWORK
	SOURCES
		src/NotesSupport.swift
	MODULES
		Foundation
		ObjectiveC
		Dispatch
		Darwin
	FLAGS
		-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/external/swift/overlays/shims/overlay-shims.modulemap
		-import-underlying-module
		-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/include/module.modulemap
		-Xcc -I${CMAKE_CURRENT_SOURCE_DIR}/include
	NATIVE_SOURCES
		src/Casts.m
		src/Categories.m
		src/Classes.m
		src/Constants.m
		src/Functions.m
		src/Geometry.m
	NATIVE_FLAGS
		-fno-objc-arc
		-fblocks
		-I${CMAKE_CURRENT_SOURCE_DIR}/include
	LINK_FLAGS
		"\"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\""
	LIBRARIES
		CoreFoundation
		Foundation
)

install(FILES Info.plist
	DESTINATION libexec/darling/System/Library/PrivateFrameworks/NotesSupport.framework/Versions/A/Resources
)
InstallSymlink("Versions/Current/Resources"
	"${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/PrivateFrameworks/NotesSupport.framework/Resources"
)

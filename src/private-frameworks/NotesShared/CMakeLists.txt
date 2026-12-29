# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(NotesShared)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT)
	return()
endif()
set(DARLING_SWIFT_STDLIB_MODULES "${CMAKE_SOURCE_DIR}/src/external/swift/stdlib-modules")
set(DARLING_SWIFT_RUNTIME_DIR "${CMAKE_SOURCE_DIR}/src/external/swift")

add_darling_swift_library(NotesShared
	PRIVATE_FRAMEWORK
	SOURCES
		src/NotesSharedActivities.swift
		src/NotesSharedAudio.swift
		src/NotesSharedCloud.swift
		src/NotesSharedCollaboration.swift
		src/NotesSharedCoreData.swift
		src/NotesSharedExtensions.swift
		src/NotesSharedFastSync.swift
		src/NotesSharedIdentifiers.swift
		src/NotesSharedLogging.swift
		src/NotesSharedNotifications.swift
		src/NotesSharedObjects.swift
		src/NotesSharedQueries.swift
		src/NotesSharedSupport.swift
	MODULES
		Foundation
		ObjectiveC
		Dispatch
		Darwin
		CoreData
		CloudKit
		AppIntents
		GroupActivities
		System
		os
	FLAGS
		-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/external/swift/overlays/shims/overlay-shims.modulemap
		-import-underlying-module
		-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/include/module.modulemap
		-Xcc -I${CMAKE_CURRENT_SOURCE_DIR}/include
	NATIVE_SOURCES
		src/NotesSharedClasses.m
		src/NotesSharedConstants.m
		src/NotesSharedEntities.m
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
		CoreData
		CloudKit
)

install(FILES Info.plist
	DESTINATION libexec/darling/System/Library/PrivateFrameworks/NotesShared.framework/Versions/A/Resources
)
InstallSymlink("Versions/Current/Resources"
	"${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/PrivateFrameworks/NotesShared.framework/Resources"
)

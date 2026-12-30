# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(FaceTimeMessageStore)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation AND TARGET swiftContacts AND TARGET CallHistory)
	set(DYLIB_COMPAT_VERSION "1.0.0")
	set(DYLIB_CURRENT_VERSION "1.0.0")
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_SWIFT_SOURCE_DIR}")

	add_darling_swift_object(FaceTimeMessageStore
		SOURCES
			src/MessageStore.swift
			src/HistoryStore.swift
		MODULES Foundation Contacts
		SUBDIR_MODULES CallHistory/CallHistory
		FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/CallHistory/swift/shims/module.modulemap"
	)

	add_darling_swift_library(FaceTimeMessageStore
		PRIVATE_FRAMEWORK
		OBJECTS ${FaceTimeMessageStore_OBJECT}
		MODULES Foundation
		LIBRARIES Foundation CallHistory "${DARLING_SWIFT_RUNTIME_DIR}/libswift_Concurrency.dylib"
		LINK_FLAGS "-Wl,-no_implicit_dylibs"
	)
	add_dependencies(swiftFaceTimeMessageStore swiftContacts)
endif()

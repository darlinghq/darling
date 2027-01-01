# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(WorkflowEditor)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(WorkflowEditor
	PRIVATE
	CURRENT_VERSION
	VERSION "A"

	SOURCES
		src/WorkflowEditor.c

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
		CoreGraphics
		AppKit

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation AND TARGET swiftCoreGraphics AND TARGET swiftAppKit AND TARGET swiftObjectiveC)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(WorkflowEditor
		SOURCES
			swift/WorkflowEditor.swift
		MODULES Foundation CoreGraphics AppKit ObjectiveC
		MODULE_SUBDIR WorkflowEditor
		FLAGS
			-Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/swift/Shims/module.modulemap"
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap"
			-enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	target_sources(WorkflowEditor PRIVATE ${WorkflowEditor_OBJECT})
	set_property(TARGET WorkflowEditor APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(WorkflowEditor PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib"
		"$<TARGET_FILE:swiftFoundation>"
		"$<TARGET_FILE:swiftCoreGraphics>"
		"$<TARGET_FILE:swiftAppKit>"
		"$<TARGET_FILE:swiftObjectiveC>")
	add_dependencies(WorkflowEditor swiftFoundation swiftCoreGraphics swiftAppKit swiftObjectiveC)
endif()

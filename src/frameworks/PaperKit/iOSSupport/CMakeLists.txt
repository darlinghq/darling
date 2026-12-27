# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

# The Mac Catalyst PaperKit, all in Swift: documents with drawings, the editor and its toolbar.
# The macOS framework of the same name has only protocols, so nothing is shared.
project(PaperKit_iOSSupport)

if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT OR NOT TARGET PencilKit_iOSSupport)
	message(STATUS "Skipping the Mac Catalyst PaperKit: it needs a Swift toolchain and the Mac Catalyst PencilKit")
	return()
endif()

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)
set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")

add_darling_swift_object(PaperKit
	SOURCES MarkupToolbarViewController.swift PaperMarkup.swift PaperMarkupViewController.swift StrokeDrawing.swift
	MODULES Foundation CoreGraphics
	MODULE_SUBDIR iOSSupport
	SUBDIR_MODULES iOSSupport/PencilKit iOSSupport/UIKit
	FLAGS -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks" -enable-library-evolution
		-Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap)

add_framework(PaperKit
	IOSSUPPORT
	TARGET_NAME PaperKit_iOSSupport
	CURRENT_VERSION
	VERSION A

	SOURCES
		${PaperKit_OBJECT}

	DEPENDENCIES
		PencilKit_iOSSupport
		UIKitCore
		system
		objc
		Foundation
		CoreGraphics
		QuartzCore
)
set_target_properties(PaperKit_iOSSupport PROPERTIES LINKER_LANGUAGE C)
set_property(TARGET PaperKit_iOSSupport APPEND_STRING PROPERTY LINK_FLAGS
	" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
target_link_libraries(PaperKit_iOSSupport PRIVATE "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
	"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib" swiftFoundation swiftCoreGraphics)

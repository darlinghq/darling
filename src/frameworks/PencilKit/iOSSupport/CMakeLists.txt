# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

# The Mac Catalyst PencilKit: the drawing model of ../src on UIKit's colors and paths, and the tool picker. A Mac Catalyst
# process looks in /System/iOSSupport first, so this framework is complete on its own.
#
# Its SDK links are in git only: generate_sdk_framework would also point framework-include/PencilKit to these headers.

set(objc_sources
	${PROJECT_SOURCE_DIR}/src/PKDrawing.m
	${PROJECT_SOURCE_DIR}/src/PKInk.m
	${PROJECT_SOURCE_DIR}/src/PKInkingTool.m
	${PROJECT_SOURCE_DIR}/src/PKStroke.m
	${PROJECT_SOURCE_DIR}/src/PKStrokePath.m
	PKPlatformUIKit.m
	PKScribbleInteraction.m
	PKToolPicker.m
)

add_framework(PencilKit
	IOSSUPPORT
	TARGET_NAME PencilKit_iOSSupport
	CURRENT_VERSION
	VERSION A

	SOURCES
		${objc_sources}
		${PROJECT_SOURCE_DIR}/src/PKSpline.c

	DEPENDENCIES
		UIKitCore
		system
		objc
		Foundation
		CoreGraphics
)
# As in the macOS framework.
set_source_files_properties(${objc_sources} PROPERTIES COMPILE_FLAGS "-fobjc-arc -Wno-unguarded-availability-new")
# Before framework-include, which has the headers of the macOS framework.
target_include_directories(PencilKit_iOSSupport BEFORE PRIVATE
	include
	${PROJECT_SOURCE_DIR}/src
	${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include
)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(PencilKit
		SOURCES "${PROJECT_SOURCE_DIR}/src/PencilKit.swift" "${PROJECT_SOURCE_DIR}/src/PKStrokePath.swift"
		MODULES Foundation CoreGraphics
		MODULE_SUBDIR iOSSupport
		SUBDIR_MODULES iOSSupport/UIKit
		FLAGS -D PENCILKIT_UIKIT -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
			-enable-library-evolution -import-underlying-module
			-Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap)
	target_sources(PencilKit_iOSSupport PRIVATE ${PencilKit_OBJECT})
	set_property(TARGET PencilKit_iOSSupport APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(PencilKit_iOSSupport PRIVATE "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" swiftFoundation swiftCoreGraphics)
endif()

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(TeaUI)

# For Mac Catalyst applications. Most of what they import is Swift, so without a toolchain nothing is built, not even
# the Objective-C classes: a framework with a part of the names would only move the failure.
if (NOT SWIFT_TOOLCHAIN_FOUND)
	message(STATUS "Skipping TeaUI.framework: no Swift toolchain")
	return()
endif()

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)
set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")

add_darling_swift_object(TeaUI
	SOURCES src/DebugDataSource.swift
	MODULES Foundation CoreGraphics ObjectiveC
	MODULE_SUBDIR iOSSupport
	SUBDIR_MODULES iOSSupport/UIKit
	# No autolinking: it would add AppKit, which UIKit's headers mention.
	FLAGS -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
		-Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap
		-disable-cross-import-overlays -enable-library-evolution
		-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)

add_framework(TeaUI
	IOSSUPPORT
	PRIVATE
	CURRENT_VERSION
	VERSION A
	SOURCES
		${TeaUI_OBJECT}
		src/TeaUI.m
	DEPENDENCIES
		UIKitCore
		system
		objc
		Foundation
)
target_compile_options(TeaUI PRIVATE -fvisibility=hidden -fno-objc-arc)
set_target_properties(TeaUI PROPERTIES LINKER_LANGUAGE C)
set_property(TARGET TeaUI APPEND_STRING PROPERTY LINK_FLAGS
	" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
target_link_libraries(TeaUI PRIVATE "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib")
# Only for their modules, which the compile reads.
add_dependencies(TeaUI swiftFoundation swiftObjectiveC)

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(NewsUI2)

# A framework of /System/iOSSupport, for Mac Catalyst applications.
if (NOT SWIFT_TOOLCHAIN_FOUND)
	message(STATUS "Skipping NewsUI2.framework: no Swift toolchain")
elseif (NOT TARGET swiftTeaFoundation OR NOT TARGET swiftFoundation OR NOT TARGET swiftCoreGraphics
		OR NOT TARGET swiftObjectiveC OR NOT TARGET UIKitCore)
	message(STATUS "Skipping NewsUI2.framework: missing required Swift/UIKit targets")
elseif (BUILD_TARGET_64BIT)
	set(DYLIB_COMPAT_VERSION "1.0.0")
	set(DYLIB_CURRENT_VERSION "1.0.0")
	set(DARLING_LIB_64BIT_ONLY TRUE)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")

	add_darling_swift_object(NewsUI2
		SOURCES src/NewsUI2.swift
		MODULES Foundation CoreGraphics ObjectiveC TeaFoundation
		MODULE_SUBDIR iOSSupport
		SUBDIR_MODULES iOSSupport/UIKit
		FLAGS -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
			-Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/../TeaFoundation/shim/module.modulemap
			-disable-cross-import-overlays -enable-library-evolution
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)

	add_framework(NewsUI2
		IOSSUPPORT
		PRIVATE
		CURRENT_VERSION
		VERSION A
		SOURCES
			${NewsUI2_OBJECT}
			src/NewsUI2.m
		DEPENDENCIES UIKitCore AppKit CoreGraphics system objc Foundation
	)
	target_compile_options(NewsUI2 PRIVATE -fvisibility=hidden -fno-objc-arc)
	set_target_properties(NewsUI2 PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET NewsUI2 APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_TOP_DIRECTORY}/src/external/swift\"")
	target_link_libraries(NewsUI2 PRIVATE
		"${DARLING_TOP_DIRECTORY}/src/external/swift/libswiftCore.dylib"
		swiftTeaFoundation swiftFoundation swiftCoreGraphics swiftObjectiveC)
	add_dependencies(NewsUI2 swiftTeaFoundation swiftFoundation swiftCoreGraphics swiftObjectiveC)
endif()

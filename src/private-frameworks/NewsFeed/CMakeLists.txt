# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(NewsFeed)

# A framework of /System/iOSSupport, for Mac Catalyst applications.
if (NOT SWIFT_TOOLCHAIN_FOUND)
	message(STATUS "Skipping NewsFeed.framework: no Swift toolchain")
elseif (NOT TARGET swiftTeaFoundation OR NOT TARGET swiftTeaSettings OR NOT TARGET swiftAppIntents
		OR NOT TARGET swiftFoundation OR NOT TARGET swiftDispatch OR NOT TARGET swiftCoreGraphics
		OR NOT TARGET swiftQuartzCore OR NOT TARGET UIKitCore)
	message(STATUS "Skipping NewsFeed.framework: missing required Swift/UIKit targets")
elseif (BUILD_TARGET_64BIT)
	set(DYLIB_COMPAT_VERSION "1.0.0")
	set(DYLIB_CURRENT_VERSION "1.0.0")
	set(DARLING_LIB_64BIT_ONLY TRUE)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")

	add_darling_swift_object(NewsFeed
		SOURCES src/NewsFeed.swift
		MODULES Foundation Combine Dispatch CoreGraphics QuartzCore AppIntents TeaFoundation TeaSettings
		MODULE_SUBDIR iOSSupport
		SUBDIR_MODULES iOSSupport/UIKit
		FLAGS -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
			-Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/../TeaFoundation/shim/module.modulemap
			-disable-cross-import-overlays -enable-library-evolution
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)

	add_framework(NewsFeed
		IOSSUPPORT
		PRIVATE
		CURRENT_VERSION
		VERSION A
		SOURCES
			${NewsFeed_OBJECT}
			src/NewsFeed.m
		DEPENDENCIES UIKitCore QuartzCore CoreGraphics system objc Foundation
	)
	target_compile_options(NewsFeed PRIVATE -fvisibility=hidden -fno-objc-arc)
	set_target_properties(NewsFeed PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET NewsFeed APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_TOP_DIRECTORY}/src/external/swift\"")
	target_link_libraries(NewsFeed PRIVATE
		"${DARLING_TOP_DIRECTORY}/src/external/swift/libswiftCore.dylib"
		"${DARLING_TOP_DIRECTORY}/src/external/swift/libswift_Concurrency.dylib"
		swiftTeaFoundation swiftTeaSettings swiftAppIntents swiftFoundation swiftDispatch swiftCoreGraphics swiftQuartzCore)
	add_dependencies(NewsFeed
		swiftTeaFoundation swiftTeaSettings swiftAppIntents swiftFoundation swiftDispatch swiftCoreGraphics swiftQuartzCore)
endif()

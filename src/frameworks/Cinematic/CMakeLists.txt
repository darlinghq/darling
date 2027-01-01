# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(Cinematic)

# The class is Swift API, and it takes AVFoundation objects through their Swift overlay (64-bit only).
if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT OR NOT TARGET swiftAVFoundation)
	message(STATUS "Skipping Cinematic.framework: no Swift toolchain or no AVFoundation overlay")
	return()
endif()

remove_sdk_framework(Cinematic)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(Cinematic
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/Cinematic"
)

set(DARLING_LIB_64BIT_ONLY TRUE)
set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
add_darling_swift_object(Cinematic
	SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/swift/CNAssetSpatialAudioInfo.swift"
	MODULES Foundation AVFoundation CoreMedia
	FLAGS -import-underlying-module -enable-library-evolution
		-Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap)

# Mac Catalyst reaches the same library by its /System/iOSSupport path: nothing here needs UIKit.
add_framework(Cinematic
	IOSSUPPORT_ALIAS
	CURRENT_VERSION
	VERSION ${FRAMEWORK_VERSION}
	SOURCES ${Cinematic_OBJECT}
	DEPENDENCIES
		AVFoundation
		CoreMedia
		system
		objc
		Foundation
)
set_target_properties(Cinematic PROPERTIES LINKER_LANGUAGE C)
set_property(TARGET Cinematic APPEND_STRING PROPERTY LINK_FLAGS
	" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
target_link_libraries(Cinematic PRIVATE
	"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" "${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib"
	swiftFoundation swiftAVFoundation swiftCoreMedia)
add_dependencies(Cinematic swiftFoundation swiftAVFoundation swiftCoreMedia)

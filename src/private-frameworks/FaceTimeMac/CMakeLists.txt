# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(FaceTimeMac)

if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT)
	return()
endif()
if (NOT TARGET UIKitCore OR NOT TARGET ConversationKit OR NOT TARGET FaceTimeAuthentication OR NOT TARGET swiftFaceTimeMacHelperCore OR NOT TARGET swiftFoundation OR NOT TARGET swiftCoreGraphics)
	return()
endif()
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)
set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_SOURCE_DIR}" DEFINITION osui_swiftui_test_flags)

# Only declares the type that a FaceTimeMac name mentions; its object is not linked.
add_darling_swift_object(FaceTimeSettingsUI
	SOURCES swift/FaceTimeSettingsUI/FaceTimeSettingsUI.swift
	MODULE_SUBDIR FaceTimeMac)
# Without library evolution: the application reads fields of its objects directly.
add_darling_swift_object(FaceTimeMac
	SOURCES swift/Launch.swift swift/MacApplicationController.swift swift/MacHelperBundle.swift swift/Menus.swift
	MODULES Foundation CoreGraphics ObjectiveC Contacts SwiftUI FaceTimeMessageStore FaceTimeAuthentication FaceTimeMacHelperCore
	MODULE_SUBDIR iOSSupport
	SUBDIR_MODULES iOSSupport/UIKit iOSSupport/ConversationKit FaceTimeMac/FaceTimeSettingsUI CallHistory/CallHistory
	# No autolinking: it would add AppKit and more, which UIKit's headers mention.
	FLAGS -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
		-Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap
		-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/swift/shims/module.modulemap
		-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/ConversationKit/swift/shims/module.modulemap
		-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/FaceTimeMacHelperCore/include/module.modulemap
		-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/CallHistory/swift/shims/module.modulemap"
		${swiftui_flags}
		-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)

add_framework(FaceTimeMac
	IOSSUPPORT
	PRIVATE
	CURRENT_VERSION
	VERSION A
	SOURCES
		src/FTRecentsController.m
		${FaceTimeMac_OBJECT}
	DEPENDENCIES
		UIKitCore
		ConversationKit
		FaceTimeAuthentication
		system
		objc
		Foundation
		CoreFoundation
		CoreGraphics
)
target_compile_options(FaceTimeMac PRIVATE -fvisibility=hidden -fno-objc-arc)
set_target_properties(FaceTimeMac PROPERTIES LINKER_LANGUAGE C)
set_property(TARGET FaceTimeMac APPEND_STRING PROPERTY LINK_FLAGS
	" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
target_link_libraries(FaceTimeMac PRIVATE "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" "${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib" swiftFaceTimeMacHelperCore swiftFoundation swiftCoreGraphics)
add_dependencies(FaceTimeMac swiftFoundation swiftCoreGraphics)

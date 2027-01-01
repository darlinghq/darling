# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(ConversationKit)

if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT OR NOT TARGET UIKitCore
		OR NOT TARGET Contacts OR NOT TARGET CallHistory
		OR NOT TARGET swiftFoundation OR NOT TARGET swiftCoreGraphics
		OR NOT TARGET swiftObjectiveC OR NOT TARGET swiftContacts OR NOT TARGET swiftSwiftUI
		OR NOT TARGET swiftFaceTimeMessageStore OR NOT TARGET swiftTelephonyUtilities)
	return()
endif()
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)
set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_SOURCE_DIR}" DEFINITION osui_swiftui_test_flags)

add_darling_swift_object(ConversationKit
	SOURCES
		swift/ConversationKit.swift
		swift/RecentsModels.swift
		swift/RecentsController.swift
	MODULES Foundation CoreGraphics ObjectiveC Contacts SwiftUI FaceTimeMessageStore
	MODULE_SUBDIR iOSSupport
	SUBDIR_MODULES iOSSupport/UIKit CallHistory/CallHistory
	FLAGS -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
		-Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap
		-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/swift/shims/module.modulemap
		-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/CallHistory/swift/shims/module.modulemap"
		${swiftui_flags}
		-enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)

add_framework(ConversationKit
	IOSSUPPORT
	PRIVATE
	CURRENT_VERSION
	VERSION A
	SOURCES
		src/CNKFeatures.m
		${ConversationKit_OBJECT}
	DEPENDENCIES
		UIKitCore
		CallHistory
		Contacts
		system
		objc
		Foundation
		CoreFoundation
		CoreGraphics
	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)
target_compile_options(ConversationKit PRIVATE -fvisibility=hidden -fno-objc-arc)
set_target_properties(ConversationKit PROPERTIES LINKER_LANGUAGE C)
set_property(TARGET ConversationKit APPEND_STRING PROPERTY LINK_FLAGS
	" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
target_link_libraries(ConversationKit PRIVATE
	"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
	"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib"
	"$<TARGET_FILE:swiftFaceTimeMessageStore>"
	"$<TARGET_FILE:swiftTelephonyUtilities>"
	"$<TARGET_FILE:swiftFoundation>"
	"$<TARGET_FILE:swiftCoreGraphics>"
	"$<TARGET_FILE:swiftObjectiveC>"
	"$<TARGET_FILE:swiftSwiftUI>")
add_dependencies(ConversationKit swiftFoundation swiftCoreGraphics swiftObjectiveC swiftContacts swiftSwiftUI swiftFaceTimeMessageStore swiftTelephonyUtilities)
target_link_options(ConversationKit PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")

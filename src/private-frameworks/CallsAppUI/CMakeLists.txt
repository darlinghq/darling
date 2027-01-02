# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(CallsAppUI)

if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT)
	return()
endif()
if (NOT TARGET UIKitCore OR NOT TARGET CommunicationsUI OR NOT TARGET CallsAppServices OR NOT TARGET swiftFaceTimeMessageStore OR NOT TARGET swiftFoundation OR NOT TARGET swiftCoreGraphics OR NOT TARGET swiftObjectiveC)
	return()
endif()
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)
set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")

add_darling_swift_object(CallsAppUI
	SOURCES swift/CallsAppUI.swift
	MODULES Foundation CoreGraphics ObjectiveC Contacts FaceTimeMessageStore
	MODULE_SUBDIR iOSSupport
	SUBDIR_MODULES iOSSupport/UIKit iOSSupport/CommunicationsUI iOSSupport/CallsAppServices CallHistory/CallHistory
	# No autolinking: it would add AppKit and more, which UIKit's headers mention.
	FLAGS -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
		-Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap
		-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/CallsAppServices/swift/shims/module.modulemap
		-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/CommunicationsUI/swift/shims/module.modulemap
		-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/CallHistory/swift/shims/module.modulemap
		-enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)

add_framework(CallsAppUI
	IOSSUPPORT
	PRIVATE
	CURRENT_VERSION
	VERSION A
	SOURCES
		${CallsAppUI_OBJECT}
	DEPENDENCIES
		UIKitCore
		CommunicationsUI
		CallsAppServices
		system
		objc
		Foundation
		CoreFoundation
		CoreGraphics
)
set_target_properties(CallsAppUI PROPERTIES LINKER_LANGUAGE C)
set_property(TARGET CallsAppUI APPEND_STRING PROPERTY LINK_FLAGS
	" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
target_link_libraries(CallsAppUI PRIVATE "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" "${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib" swiftFaceTimeMessageStore swiftFoundation swiftCoreGraphics swiftObjectiveC)
add_dependencies(CallsAppUI swiftFaceTimeMessageStore swiftFoundation swiftCoreGraphics swiftObjectiveC swiftContacts)

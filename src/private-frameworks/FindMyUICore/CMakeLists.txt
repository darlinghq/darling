# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(FindMyUICore)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(FindMyUICore
	IOSSUPPORT
	PRIVATE
	CURRENT_VERSION
	VERSION "A"

	SOURCES
		src/FindMyUICore.c

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
		CoreGraphics
		Contacts
		UIKitCore

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET FindMyCore AND TARGET FindMyBase AND TARGET swiftFeatureFlags AND TARGET swiftos AND TARGET swiftSwiftUI AND TARGET swiftFoundation AND TARGET swiftContacts AND TARGET swiftCoreGraphics AND TARGET swiftObjectiveC AND TARGET UIKitCore)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_SOURCE_DIR}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(FindMyUICore
		SOURCES
			swift/FormattingAndAlerts.swift
			swift/BadgeAndSymbols.swift
			swift/ControlsAndPlatter.swift
			swift/OnboardingAndModals.swift
		MODULES SwiftUI Foundation Contacts CoreGraphics ObjectiveC
		MODULE_SUBDIR iOSSupport
		SUBDIR_MODULES iOSSupport/UIKit FindMyCore/FindMyCore FindMyBase/FindMyBase
		FLAGS ${swiftui_flags}
			-F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap"
			-enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	target_sources(FindMyUICore PRIVATE ${FindMyUICore_OBJECT})
	set_property(TARGET FindMyUICore APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(FindMyUICore PRIVATE
		"$<TARGET_FILE:FindMyCore>"
		"$<TARGET_FILE:FindMyBase>"
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
	foreach (module IN ITEMS SwiftUI Foundation Contacts CoreGraphics ObjectiveC)
		target_link_libraries(FindMyUICore PRIVATE "$<TARGET_FILE:swift${module}>")
		add_dependencies(FindMyUICore swift${module})
	endforeach()
	add_dependencies(FindMyUICore FindMyCore FindMyBase)
	target_link_options(FindMyUICore PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")
endif()

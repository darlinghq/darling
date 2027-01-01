# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(ReminderKitInternal)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(ReminderKitInternal
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/ReminderKitInternal.c

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT
		AND TARGET ReminderKit AND TARGET Accounts AND TARGET Contacts
		AND TARGET CoreLocation AND TARGET UserNotifications
		AND TARGET swiftCombine AND TARGET swiftContacts AND TARGET swiftFoundation
		AND TARGET swiftCoreLocation AND TARGET swiftDispatch AND TARGET swiftObjectiveC
		AND TARGET swiftDarwin)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	set(_rki_extra_flags)
	set(_rki_deps_map "${CMAKE_CURRENT_BINARY_DIR}/rki-deps.modulemap")
	set(_rki_deps_content "")
	if (NOT EXISTS "${DARLING_SWIFT_SDK}/System/Library/PrivateFrameworks/ReminderKit.framework/Modules/module.modulemap")
		string(APPEND _rki_deps_content
			"module ReminderKit [system] {\n"
			"    umbrella header \"${CMAKE_SOURCE_DIR}/src/private-frameworks/ReminderKit/include/ReminderKit/ReminderKit.h\"\n"
			"    export *\n"
			"}\n")
		list(APPEND _rki_extra_flags -I "${CMAKE_SOURCE_DIR}/src/private-frameworks/ReminderKit/include")
	endif()
	if (NOT EXISTS "${DARLING_SWIFT_SDK}/System/Library/Frameworks/Accounts.framework/Modules/module.modulemap")
		string(APPEND _rki_deps_content
			"module Accounts [system] {\n"
			"    umbrella header \"${CMAKE_SOURCE_DIR}/src/frameworks/Accounts/include/Accounts/Accounts.h\"\n"
			"    export *\n"
			"}\n")
		list(APPEND _rki_extra_flags -I "${CMAKE_SOURCE_DIR}/src/frameworks/Accounts/include")
	endif()
	if (NOT EXISTS "${DARLING_SWIFT_SDK}/System/Library/Frameworks/UserNotifications.framework/Modules/module.modulemap")
		string(APPEND _rki_deps_content
			"module UserNotifications [system] {\n"
			"    umbrella header \"${CMAKE_SOURCE_DIR}/src/frameworks/UserNotifications/include/UserNotifications/UserNotifications.h\"\n"
			"    export *\n"
			"}\n")
		list(APPEND _rki_extra_flags -I "${CMAKE_SOURCE_DIR}/src/frameworks/UserNotifications/include")
	endif()
	if (_rki_deps_content)
		_darling_swift_write_if_different("${_rki_deps_map}" "${_rki_deps_content}")
		list(APPEND _rki_extra_flags -Xcc "-fmodule-map-file=${_rki_deps_map}")
	endif()

	add_darling_swift_object(ReminderKitInternal
		SOURCES
			swift/Promise.swift
			swift/CombineHelpers.swift
			swift/Extensions.swift
			swift/FeaturesAndGrocery.swift
			swift/OperationsAndNotifications.swift
			swift/CodableHashtagsAndPicker.swift
			swift/NavigationSpecifier.swift
		MODULES Combine Contacts Foundation CoreLocation Dispatch ObjectiveC Darwin
		MODULE_SUBDIR ReminderKitInternal
		FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-F "${DARLING_SWIFT_SDK}/System/Library/PrivateFrameworks"
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap"
			${_rki_extra_flags})
	target_sources(ReminderKitInternal PRIVATE ${ReminderKitInternal_OBJECT})
	set_property(TARGET ReminderKitInternal APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(ReminderKitInternal PRIVATE
		ReminderKit
		Accounts
		Contacts
		CoreLocation
		UserNotifications
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
	add_dependencies(ReminderKitInternal ReminderKit Accounts Contacts CoreLocation UserNotifications)
	foreach (module IN ITEMS Combine Contacts Foundation CoreLocation Dispatch ObjectiveC Darwin)
		target_link_libraries(ReminderKitInternal PRIVATE "$<TARGET_FILE:swift${module}>")
		add_dependencies(ReminderKitInternal swift${module})
	endforeach()
endif()

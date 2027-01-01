# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(GameStoreKit)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

if (TARGET swiftSwiftUI AND TARGET swiftAppState AND TARGET swiftGameServices AND TARGET swift_JetEngine_SwiftUI)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_SWIFT_SOURCE_DIR}")
	get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_SOURCE_DIR}" DEFINITION osui_swiftui_test_flags)

	set(modulemaps)
	foreach(map GameStoreKit/swift/shims JetEngine/swift/shims AppleMediaServices/swift/shims)
		list(APPEND modulemaps -Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/../${map}/module.modulemap")
	endforeach()
	list(APPEND modulemaps -Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap")

	set(swift_modules Foundation AppKit AVFoundation SwiftUI Combine Observation AppState GameServices)
	add_darling_swift_object(GameStoreKit
		SOURCES
			swift/Actions.swift
			swift/Bootstrap.swift
			swift/Services.swift
			swift/Support.swift
			swift/Values.swift
			swift/Views.swift
		MODULES ${swift_modules}
		SUBDIR_MODULES JetEngine/JetEngine JetEngine/_JetEngine_SwiftUI AppleMediaServices/AppleMediaServices
		MODULE_SUBDIR GameStoreKit
		# No autolinking: the framework names its Swift libraries below.
		FLAGS ${modulemaps} ${swiftui_flags}
			-enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	add_darling_swift_library(GameStoreKit
		PRIVATE_FRAMEWORK
		OBJECTS ${GameStoreKit_OBJECT}
		MODULES ${swift_modules}
		LINK_FLAGS
			"\"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\""
		LIBRARIES JetEngine swift_JetEngine_SwiftUI AppleMediaServices
	)
	add_dependencies(swiftGameStoreKit JetEngine swift_JetEngine_SwiftUI AppleMediaServices)
endif()

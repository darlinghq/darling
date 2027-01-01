# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(SharedWithYou)

remove_sdk_framework(SharedWithYou)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(SharedWithYou
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/SharedWithYou"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(SharedWithYou
	CURRENT_VERSION
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/SWAttributionView.m
		src/SWCollaborationView.m
		src/SWHighlight.m
		src/SWHighlightCenter.m
		src/SWHighlightChangeEvent.m
		src/_SWCollaborationButtonView.m
		src/_SWCollaborationToolbarItem.m

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit
		UniformTypeIdentifiers
)
target_include_directories(SharedWithYou PRIVATE include)
# __isPlatformVersionAtLeast, for @available
target_link_libraries(SharedWithYou PRIVATE clang_rt_osx)
target_compile_options(SharedWithYou PRIVATE -fobjc-arc)

# The Swift API is part of the framework, as on macOS. It takes SwiftUI views.
if (TARGET swiftSwiftUI)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	# What importing the module SwiftUI needs; set where SwiftUI is built.
	get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_SOURCE_DIR}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(SharedWithYou
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/swift/SharedWithYou.swift"
		MODULES SwiftUI AppKit Foundation
		FLAGS -import-underlying-module -enable-library-evolution -module-link-name SharedWithYou
			${swiftui_flags})
	add_darling_swift_object(SharedWithYouToolbar
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/swift/ToolbarItem.swift"
		MODULES SwiftUI AppKit Foundation
		FLAGS -module-abi-name SharedWithYou -enable-library-evolution ${swiftui_flags}
			-Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/swift/module.modulemap")
	target_sources(SharedWithYou PRIVATE ${SharedWithYou_OBJECT} ${SharedWithYouToolbar_OBJECT})
	set_property(TARGET SharedWithYou APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(SharedWithYou PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" swiftFoundation swiftAppKit swiftSwiftUI)
	add_dependencies(SharedWithYou swiftFoundation swiftAppKit swiftSwiftUI)
endif()

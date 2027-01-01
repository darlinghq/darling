# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(TeaUI)

# For Mac Catalyst applications. Most of what they import is Swift, so without a toolchain or its
# TeaFoundation/TeaSettings dependencies nothing is built, not even the Objective-C classes.
if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT OR NOT TARGET swiftTeaFoundation OR NOT TARGET swiftTeaSettings)
	message(STATUS "Skipping TeaUI.framework: requires 64-bit Swift toolchain, TeaFoundation, and TeaSettings")
	return()
endif()

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)
set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")

set(teaui_sources
	src/DebugDataSource.swift
	src/UIKitExtensions.swift
	src/SettingsExtensions.swift
	src/DebugUI.swift
	src/ContainerAndScene.swift
	src/CommandsAndRadar.swift
	src/NavigationAndHandlers.swift
)
set(teaui_modules
	Foundation
	CoreGraphics
	ObjectiveC
	Dispatch
	TeaFoundation
	TeaSettings
)
set(teaui_flags
	-F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
	-Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap
	-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/TeaFoundation/shim/module.modulemap
	-disable-cross-import-overlays -enable-library-evolution
	-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
)
set(teaui_swift_deps
	swiftFoundation
	swiftObjectiveC
	swiftCoreGraphics
	swiftDispatch
	swiftTeaFoundation
	swiftTeaSettings
)
if (TARGET swiftSwiftUI)
	get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_SOURCE_DIR}" DEFINITION osui_swiftui_test_flags)
	list(APPEND teaui_sources src/UISettingProperty.swift)
	list(APPEND teaui_modules SwiftUI)
	list(APPEND teaui_flags ${swiftui_flags})
	list(APPEND teaui_swift_deps swiftSwiftUI)
endif()

add_darling_swift_object(TeaUI
	SOURCES ${teaui_sources}
	MODULES ${teaui_modules}
	MODULE_SUBDIR iOSSupport
	SUBDIR_MODULES iOSSupport/UIKit
	# No autolinking: it would add AppKit, which UIKit's headers mention.
	FLAGS ${teaui_flags})

add_framework(TeaUI
	IOSSUPPORT
	PRIVATE
	CURRENT_VERSION
	VERSION A
	SOURCES
		${TeaUI_OBJECT}
		src/TeaUI.m
	DEPENDENCIES
		UIKitCore
		# UIFont comes from AppKit, which UIKitCore re-exports. It is named here because the AppKit stand-in that
		# SwiftUI brings has the same install name and would be found in its place.
		AppKit
		system
		objc
		Foundation
)
target_compile_options(TeaUI PRIVATE -fvisibility=hidden -fno-objc-arc)
set_target_properties(TeaUI PROPERTIES LINKER_LANGUAGE C)
set_property(TARGET TeaUI APPEND_STRING PROPERTY LINK_FLAGS
	" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
target_link_libraries(TeaUI PRIVATE "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" ${teaui_swift_deps})
add_dependencies(TeaUI ${teaui_swift_deps})

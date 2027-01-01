# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(PodcastsUI)

# A Mac Catalyst framework: the Podcasts app links it from /System/iOSSupport.
if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT OR NOT TARGET UIKitCore
		OR NOT TARGET swiftDispatch OR NOT TARGET swiftFoundation OR NOT TARGET swiftCoreFoundation
		OR NOT TARGET swiftCoreGraphics OR NOT TARGET swiftObjectiveC OR NOT TARGET swiftos
		OR NOT TARGET swiftDarwin OR NOT TARGET swiftAppKit OR NOT TARGET swiftCombine OR NOT TARGET swiftSwiftUI)
	return()
endif()
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)
set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_SOURCE_DIR}" DEFINITION osui_swiftui_test_flags)

set(modulemaps)
foreach(map PodcastsUI/swift/shims JetEngine/swift/shims JetUI/swift/shims)
	list(APPEND modulemaps -Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/../${map}/module.modulemap")
endforeach()

add_darling_swift_object(PodcastsUI
	SOURCES
		swift/Extensions.swift
		swift/Services.swift
		swift/Support.swift
		swift/UI.swift
		swift/Values.swift
		swift/Views.swift
	MODULES Dispatch Foundation CoreGraphics ObjectiveC os Darwin Combine SwiftUI
	SUBDIR_MODULES iOSSupport/UIKit JetEngine/JetEngine JetUI/JetUI PodcastsFoundation/PodcastsFoundation
	MODULE_SUBDIR iOSSupport
	FLAGS -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks" ${modulemaps}
		-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap"
		${swiftui_flags}
		-enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)

add_framework(PodcastsUI
	IOSSUPPORT
	PRIVATE
	CURRENT_VERSION
	VERSION A
	SOURCES
		src/PodcastsUI.m
		${PodcastsUI_OBJECT}
	DEPENDENCIES
		UIKitCore
		JetEngine
		JetUI
		PodcastsFoundation
		system
		objc
		Foundation
		CoreFoundation
		CoreGraphics
	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)
target_include_directories(PodcastsUI PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/swift/shims"
	"${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include")
target_compile_options(PodcastsUI PRIVATE -fvisibility=hidden -fno-objc-arc)
set_target_properties(PodcastsUI PROPERTIES LINKER_LANGUAGE C)
set_property(TARGET PodcastsUI APPEND_STRING PROPERTY LINK_FLAGS
	" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
target_link_libraries(PodcastsUI PRIVATE
	"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
	"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
foreach (module IN ITEMS Dispatch Foundation CoreFoundation CoreGraphics ObjectiveC os Darwin Combine SwiftUI)
	target_link_libraries(PodcastsUI PRIVATE "$<TARGET_FILE:swift${module}>")
	add_dependencies(PodcastsUI swift${module})
endforeach()
add_dependencies(PodcastsUI JetEngine JetUI PodcastsFoundation)
target_link_options(PodcastsUI PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")

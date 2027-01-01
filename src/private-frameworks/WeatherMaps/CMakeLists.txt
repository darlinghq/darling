# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(WeatherMaps)

# Nearly all of it is Swift: without the toolchain or a dependency nothing is built, so that no empty
# framework is installed.
if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT
		OR NOT TARGET WeatherCore OR NOT TARGET CoreLocation OR NOT TARGET swiftWeatherKit
		OR NOT TARGET swiftTeaSettings OR NOT TARGET swiftTeaFoundation OR NOT TARGET swiftSwiftUI
		OR NOT TARGET swiftFoundation OR NOT TARGET swiftCoreGraphics OR NOT TARGET swiftCoreLocation
		OR NOT TARGET swiftDispatch OR NOT TARGET swiftos OR NOT TARGET swiftObjectiveC OR NOT TARGET swiftDarwin
		OR NOT TARGET UIKitCore)
	message(STATUS "Skipping WeatherMaps.framework: requires a 64-bit Swift toolchain and its dependencies")
	return()
endif()

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(WeatherMaps
	IOSSUPPORT
	PRIVATE
	CURRENT_VERSION
	VERSION "A"

	SOURCES
		src/WeatherMaps.c

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
		CoreGraphics
		UIKitCore

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_SOURCE_DIR}" DEFINITION osui_swiftui_test_flags)
add_darling_swift_object(WeatherMaps
	SOURCES
		swift/SettingsAndExtensions.swift
		swift/OverlayAndStatistics.swift
		swift/ProtocolsAndControllers.swift
		swift/ButtonGroups.swift
		swift/WeatherMapView.swift
	MODULES TeaSettings TeaFoundation WeatherKit SwiftUI Foundation CoreGraphics os ObjectiveC
	MODULE_SUBDIR iOSSupport
	SUBDIR_MODULES iOSSupport/UIKit WeatherCore/WeatherCore
	FLAGS ${swiftui_flags}
		-F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
		-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/TeaFoundation/shim/module.modulemap"
		-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap"
		-enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
target_sources(WeatherMaps PRIVATE ${WeatherMaps_OBJECT})
set_property(TARGET WeatherMaps APPEND_STRING PROPERTY LINK_FLAGS
	" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
target_link_libraries(WeatherMaps PRIVATE
	"$<TARGET_FILE:WeatherCore>"
	"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
	"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
foreach (module IN ITEMS TeaSettings TeaFoundation WeatherKit SwiftUI Foundation CoreGraphics os ObjectiveC)
	target_link_libraries(WeatherMaps PRIVATE "$<TARGET_FILE:swift${module}>")
	add_dependencies(WeatherMaps swift${module})
endforeach()
add_dependencies(WeatherMaps WeatherCore)
target_link_options(WeatherMaps PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(WeatherMaps)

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

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET WeatherCore AND TARGET CoreLocation AND TARGET swiftWeatherKit AND TARGET swiftTeaSettings AND TARGET swiftTeaFoundation AND TARGET swiftSwiftUI AND TARGET swiftFoundation AND TARGET swiftCoreGraphics AND TARGET swiftCoreLocation AND TARGET swiftDispatch AND TARGET swiftos AND TARGET swiftObjectiveC AND TARGET swiftDarwin AND TARGET UIKitCore)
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
endif()

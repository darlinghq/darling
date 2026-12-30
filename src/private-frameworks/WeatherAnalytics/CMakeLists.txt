# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(WeatherAnalytics)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(WeatherAnalytics
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/WeatherAnalytics.c

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
		CoreLocation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftAppAnalytics AND TARGET swiftTeaSettings AND TARGET swiftTeaFoundation AND TARGET swiftFoundation AND TARGET swiftCoreLocation AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(WeatherAnalytics
		SOURCES
			swift/EnumsAndSettings.swift
			swift/DataEvents.swift
			swift/EventsAndTelemetry.swift
		MODULES AppAnalytics TeaSettings TeaFoundation Foundation CoreLocation ObjectiveC Darwin
		MODULE_SUBDIR WeatherAnalytics
		FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/TeaFoundation/shim/module.modulemap"
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap")
	target_sources(WeatherAnalytics PRIVATE ${WeatherAnalytics_OBJECT})
	set_property(TARGET WeatherAnalytics APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(WeatherAnalytics PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
	foreach (module IN ITEMS AppAnalytics TeaSettings TeaFoundation Foundation CoreLocation ObjectiveC Darwin)
		target_link_libraries(WeatherAnalytics PRIVATE "$<TARGET_FILE:swift${module}>")
		add_dependencies(WeatherAnalytics swift${module})
	endforeach()
endif()

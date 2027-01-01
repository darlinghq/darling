# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(WeatherCore)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(WeatherCore
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/WeatherCore.c

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
		CoreLocation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

if (TARGET CoreLocation AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftTeaSettings AND TARGET swiftTeaFoundation AND TARGET swiftFoundation AND TARGET swiftCoreLocation AND TARGET swiftDispatch AND TARGET swiftos AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(WeatherCore
		SOURCES
			swift/Extensions.swift
			swift/BeaufortAndUnits.swift
			swift/UnitManager.swift
			swift/EnvironmentAndSubConfigs.swift
			swift/AppConfiguration.swift
			swift/Settings.swift
			swift/Location.swift
			swift/LocationOfInterest.swift
			swift/LocationModels.swift
		MODULES TeaSettings TeaFoundation Foundation CoreLocation Dispatch os ObjectiveC Darwin
		MODULE_SUBDIR WeatherCore
		FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/TeaFoundation/shim/module.modulemap"
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap")
	target_sources(WeatherCore PRIVATE ${WeatherCore_OBJECT})
	set_property(TARGET WeatherCore APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(WeatherCore PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
	foreach (module IN ITEMS TeaSettings TeaFoundation Foundation CoreLocation Dispatch os ObjectiveC Darwin)
		target_link_libraries(WeatherCore PRIVATE "$<TARGET_FILE:swift${module}>")
		add_dependencies(WeatherCore swift${module})
	endforeach()
endif()

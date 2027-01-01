# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(WeatherUI)

# For Mac Catalyst applications, and all Swift: without a toolchain and WeatherKit nothing is built.
if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT OR NOT TARGET swiftFoundation OR NOT TARGET swiftWeatherKit
		OR NOT TARGET swiftos)
	message(STATUS "Skipping WeatherUI.framework: requires 64-bit Swift toolchain, Foundation, os and WeatherKit")
	return()
endif()

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)
set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")

add_darling_swift_object(WeatherUI
	SOURCES
		src/Formatting.swift
		src/ConditionIcon.swift
	MODULES Foundation CoreGraphics CoreLocation ObjectiveC Darwin os WeatherKit
	MODULE_SUBDIR iOSSupport
	SUBDIR_MODULES iOSSupport/UIKit
	# No autolinking: it would add AppKit, which UIKit's headers mention.
	FLAGS -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
		-Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap
		-disable-cross-import-overlays -enable-library-evolution
		-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)

add_framework(WeatherUI
	IOSSUPPORT
	PRIVATE
	CURRENT_VERSION
	VERSION A
	SOURCES
		${WeatherUI_OBJECT}
	DEPENDENCIES
		UIKitCore
		system
		objc
		Foundation
)
set_target_properties(WeatherUI PROPERTIES LINKER_LANGUAGE C)
set_property(TARGET WeatherUI APPEND_STRING PROPERTY LINK_FLAGS
	" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
set(weatherui_swift_deps swiftFoundation swiftCoreGraphics swiftCoreLocation swiftObjectiveC swiftDarwin swiftos swiftWeatherKit)
target_link_libraries(WeatherUI PRIVATE "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" ${weatherui_swift_deps})
add_dependencies(WeatherUI ${weatherui_swift_deps})

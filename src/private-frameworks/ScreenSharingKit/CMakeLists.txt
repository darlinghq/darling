# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(ScreenSharingKit)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(ScreenSharingKit
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/ScreenSharingKit.c

	DEPENDENCIES
		system
		objc
		AppKit
		Foundation
		CoreFoundation
		CoreGraphics
		QuartzCore
		LocalAuthentication
		UniformTypeIdentifiers

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFeatureFlags AND TARGET swiftCombine AND TARGET swiftNetwork AND TARGET swiftUniversalHID AND TARGET swiftScreenContinuityServices AND TARGET swiftAppKit AND TARGET swiftFoundation AND TARGET swiftCoreGraphics AND TARGET swiftQuartzCore AND TARGET swiftUniformTypeIdentifiers AND TARGET swiftDispatch AND TARGET swiftos AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(ScreenSharingKit
		SOURCES
			swift/CoreTypesAndEnums.swift
			swift/ExtensionsAndUtilities.swift
			swift/Protocols.swift
			swift/ConcretePrimitives.swift
			swift/ConcreteSystemPrimitives.swift
			swift/ConcreteAuthAndTransport.swift
			swift/ScreenSharingSession.swift
		MODULES FeatureFlags Combine Network UniversalHID ScreenContinuityServices AppKit Foundation CoreGraphics QuartzCore UniformTypeIdentifiers Dispatch os ObjectiveC Darwin
		MODULE_SUBDIR ScreenSharingKit
		FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-I${CMAKE_CURRENT_SOURCE_DIR}/include"
			-Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/shim/module.modulemap"
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/UniversalHID/shims/module.modulemap"
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap")
	target_sources(ScreenSharingKit PRIVATE ${ScreenSharingKit_OBJECT})
	set_property(TARGET ScreenSharingKit APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(ScreenSharingKit PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
	foreach (module IN ITEMS FeatureFlags Combine Network UniversalHID ScreenContinuityServices AppKit Foundation CoreGraphics QuartzCore UniformTypeIdentifiers Dispatch os ObjectiveC Darwin)
		target_link_libraries(ScreenSharingKit PRIVATE "$<TARGET_FILE:swift${module}>")
		add_dependencies(ScreenSharingKit swift${module})
	endforeach()
endif()

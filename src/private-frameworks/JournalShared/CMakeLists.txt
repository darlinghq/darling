# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(JournalShared)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(JournalShared
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/JournalShared.c

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
		CoreGraphics
		CoreLocation
		CoreData
		CloudKit
		AVFoundation
		AVFAudio # re-exported by AVFoundation
		CoreMedia
		CoreSpotlight
		UniformTypeIdentifiers

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFeatureFlags AND TARGET swiftFoundation AND TARGET swiftCoreGraphics AND TARGET swiftCoreLocation AND TARGET swiftCoreData AND TARGET swiftCloudKit AND TARGET swiftAVFoundation AND TARGET swiftUniformTypeIdentifiers AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(JournalShared
		SOURCES
			swift/CoreEnums.swift
			swift/ServicesAndConfig.swift
			swift/DiagnosticsAndMedia.swift
			swift/Extensions.swift
			swift/AssetMetadataMedia.swift
			swift/AssetMetadataLocationAndHealth.swift
			swift/AssetMetadataWellnessAndReader.swift
		MODULES FeatureFlags Foundation CoreGraphics CoreLocation CoreData CloudKit AVFoundation UniformTypeIdentifiers ObjectiveC Darwin
		MODULE_SUBDIR JournalShared
		FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap")
	target_sources(JournalShared PRIVATE ${JournalShared_OBJECT})
	set_property(TARGET JournalShared APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(JournalShared PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
	foreach (module IN ITEMS FeatureFlags Foundation CoreGraphics CoreLocation CoreData CloudKit AVFoundation UniformTypeIdentifiers ObjectiveC Darwin)
		target_link_libraries(JournalShared PRIVATE "$<TARGET_FILE:swift${module}>")
		add_dependencies(JournalShared swift${module})
	endforeach()
endif()

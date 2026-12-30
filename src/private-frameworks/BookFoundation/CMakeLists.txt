# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(BookFoundation)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(BookFoundation
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/BookFoundation.m

	DEPENDENCIES
		system
		objc
		Accounts
		Foundation
		CoreFoundation
		CoreGraphics

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_include_directories(BookFoundation PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_compile_options(BookFoundation PRIVATE -fobjc-arc)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFeatureFlags AND TARGET swiftFoundation AND TARGET swiftCoreGraphics AND TARGET swiftDispatch AND TARGET swiftos AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(BookFoundation
		SOURCES
			swift/ExtensionsAndUtilities.swift
			swift/Utilities.swift
			swift/FeatureFlagsAndEnums.swift
			swift/CatalogModels.swift
			swift/CatalogService.swift
			swift/LibraryModels.swift
			swift/ContentProtocols.swift
			swift/ContentConcreteTypes.swift
		MODULES FeatureFlags Foundation CoreGraphics Dispatch os ObjectiveC Darwin
		MODULE_SUBDIR BookFoundation
		FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-I${CMAKE_CURRENT_SOURCE_DIR}/include"
			-Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/shim/module.modulemap"
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap")
	target_sources(BookFoundation PRIVATE ${BookFoundation_OBJECT})
	set_property(TARGET BookFoundation APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(BookFoundation PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
	foreach (module IN ITEMS FeatureFlags Foundation CoreGraphics Dispatch os ObjectiveC Darwin)
		target_link_libraries(BookFoundation PRIVATE "$<TARGET_FILE:swift${module}>")
		add_dependencies(BookFoundation swift${module})
	endforeach()
endif()

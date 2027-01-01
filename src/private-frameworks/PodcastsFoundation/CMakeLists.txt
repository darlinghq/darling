# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(PodcastsFoundation)

remove_sdk_framework(PodcastsFoundation
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")
set(DARLING_LIB_64BIT_ONLY TRUE)

generate_sdk_framework(PodcastsFoundation
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/PodcastsFoundation"
	PRIVATE
)

add_framework(PodcastsFoundation
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/PodcastsFoundationConstants.m
		src/PodcastsFoundationClasses.m
		src/PodcastsFoundationFunctions.m

	DEPENDENCIES
		system
		objc
		Foundation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(PodcastsFoundation PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(PodcastsFoundation PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT
		AND TARGET swiftFoundation AND TARGET swiftCoreFoundation AND TARGET swiftos
		AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(PodcastsFoundation
		SOURCES
			swift/Metrics.swift
			swift/CoreModels.swift
			swift/PlaybackAndErrors.swift
			swift/LoggerAndExtensions.swift
			swift/TypesForPodcastsUI.swift
		MODULES Foundation CoreFoundation os ObjectiveC Darwin
		MODULE_SUBDIR PodcastsFoundation
		FLAGS -enable-library-evolution
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap"
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	target_sources(PodcastsFoundation PRIVATE ${PodcastsFoundation_OBJECT})
	set_property(TARGET PodcastsFoundation APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(PodcastsFoundation PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
	foreach (module IN ITEMS Foundation CoreFoundation os ObjectiveC Darwin)
		target_link_libraries(PodcastsFoundation PRIVATE "$<TARGET_FILE:swift${module}>")
		add_dependencies(PodcastsFoundation swift${module})
	endforeach()
endif()

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(_Coherence_CloudKit_Private)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(_Coherence_CloudKit_Private
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/_Coherence_CloudKit_Private.c

	DEPENDENCIES
		system
		objc
		Foundation
		CloudKit

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET Coherence AND TARGET swiftCloudKitCode AND TARGET swiftCloudKit AND TARGET swiftFoundation AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	set(cckp_modules CloudKitCode CloudKit Foundation ObjectiveC Darwin)
	if (TARGET swiftCoreLocation)
		list(APPEND cckp_modules CoreLocation)
	endif()
	add_darling_swift_object(_Coherence_CloudKit_Private
		SOURCES
			swift/CRCKMergeable.swift
		MODULES ${cckp_modules}
		SUBDIR_MODULES Coherence/Coherence
		MODULE_SUBDIR _Coherence_CloudKit_Private
		FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap")
	target_sources(_Coherence_CloudKit_Private PRIVATE ${_Coherence_CloudKit_Private_OBJECT})
	set_property(TARGET _Coherence_CloudKit_Private APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/private-frameworks/CloudKitCode\" \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(_Coherence_CloudKit_Private PRIVATE
		Coherence
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
	add_dependencies(_Coherence_CloudKit_Private Coherence)
	foreach (module IN LISTS cckp_modules)
		target_link_libraries(_Coherence_CloudKit_Private PRIVATE "$<TARGET_FILE:swift${module}>")
		add_dependencies(_Coherence_CloudKit_Private swift${module})
	endforeach()
endif()

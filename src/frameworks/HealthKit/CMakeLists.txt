# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(HealthKit)

remove_sdk_framework(HealthKit)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(HealthKit
	VERSION A
	HEADER "include/HealthKit"
)

# HealthKit came to macOS in version 13, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

set(HealthKit_SOURCES
	src/HKCategorySample.m
	src/HKDefines.m
	src/HKHealthStore.m
	src/HKObject.m
	src/HKObjectType.m
	src/HKSample.m
	src/HKStateOfMind.m
	src/HKTypeIdentifiers.m
)

add_framework(HealthKit
	CURRENT_VERSION
	VERSION A

	SOURCES
		${HealthKit_SOURCES}

	DEPENDENCIES
		system
		objc
		Foundation
)
# For these files only, as in PencilKit.
set_source_files_properties(${HealthKit_SOURCES} PROPERTIES COMPILE_FLAGS "-fobjc-arc")
target_include_directories(HealthKit PRIVATE include)

# The Swift API is part of the framework itself (as in PencilKit).
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(HealthKit
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/HealthKit.swift"
		MODULES Foundation
		FLAGS -enable-library-evolution -import-underlying-module)
	target_sources(HealthKit PRIVATE ${HealthKit_OBJECT})
	set_property(TARGET HealthKit APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(HealthKit PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" "${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib" swiftFoundation)
endif()

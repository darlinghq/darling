# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(FindMyBase)

remove_sdk_framework(FindMyBase
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")
set(DARLING_LIB_64BIT_ONLY TRUE)

generate_sdk_framework(FindMyBase
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/FindMyBase"
	PRIVATE
)

add_framework(FindMyBase
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/FindMyBase.c

	DEPENDENCIES
		system

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFeatureFlags AND TARGET swiftos)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(FindMyBase
		SOURCES
			swift/FindMyBase.swift
		MODULES FeatureFlags os
		MODULE_SUBDIR FindMyBase
		FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap)
	target_sources(FindMyBase PRIVATE ${FindMyBase_OBJECT})
	set_property(TARGET FindMyBase APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(FindMyBase PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib"
		"$<TARGET_FILE:swiftFeatureFlags>"
		"$<TARGET_FILE:swiftos>")
	add_dependencies(FindMyBase swiftFeatureFlags swiftos)
endif()

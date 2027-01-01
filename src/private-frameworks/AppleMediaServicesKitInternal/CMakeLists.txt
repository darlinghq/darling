# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(AppleMediaServicesKitInternal)

remove_sdk_framework(AppleMediaServicesKitInternal
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")
set(DARLING_LIB_64BIT_ONLY TRUE)

generate_sdk_framework(AppleMediaServicesKitInternal
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AppleMediaServicesKitInternal"
	PRIVATE
)

add_framework(AppleMediaServicesKitInternal
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/AppleMediaServicesKitInternal.c

	DEPENDENCIES
		system

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(AppleMediaServicesKitInternal
		SOURCES
			swift/AppleMediaServicesKitInternal.swift
		MODULE_SUBDIR AppleMediaServicesKitInternal
		FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	target_sources(AppleMediaServicesKitInternal PRIVATE ${AppleMediaServicesKitInternal_OBJECT})
	set_property(TARGET AppleMediaServicesKitInternal APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(AppleMediaServicesKitInternal PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib")
endif()

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(Home)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(Home
	IOSSUPPORT
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/Home.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_compile_options(Home PRIVATE -fvisibility=hidden -fno-objc-arc)

# The Swift names that the Home application imports. They do nothing and log.
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(Home
		SOURCES swift/Home.swift
		MODULES Foundation ObjectiveC
		MODULE_SUBDIR iOSSupport
		# No autolinking: the shim header would add frameworks that are not linked here.
		FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/Home/swift/shims/module.modulemap")
	target_sources(Home PRIVATE ${Home_OBJECT})
	target_link_libraries(Home PRIVATE HomeKit NetAppsUtilities)
	set_property(TARGET Home APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(Home PRIVATE "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" "${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
	foreach (module IN ITEMS Foundation ObjectiveC)
		target_link_libraries(Home PRIVATE "$<TARGET_FILE:swift${module}>")
		add_dependencies(Home swift${module})
	endforeach()
endif()

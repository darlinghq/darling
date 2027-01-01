# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(HomeDataModel)

if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT)
	return()
endif()
if (NOT TARGET HomeKit OR NOT TARGET swiftFeatureFlags OR NOT TARGET swiftFoundation OR NOT TARGET swiftos)
	return()
endif()
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)
set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")

add_darling_swift_object(HomeDataModel
	SOURCES swift/HomeDataModel.swift
	MODULES Foundation FeatureFlags os
	MODULE_SUBDIR iOSSupport
	FLAGS -Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap
		-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/swift/shims/module.modulemap
		-enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)

add_framework(HomeDataModel
	IOSSUPPORT
	PRIVATE
	CURRENT_VERSION
	VERSION A
	SOURCES
		${HomeDataModel_OBJECT}
	DEPENDENCIES
		HomeKit
		system
		objc
		Foundation
		CoreFoundation
)
set_target_properties(HomeDataModel PROPERTIES LINKER_LANGUAGE C)
set_property(TARGET HomeDataModel APPEND_STRING PROPERTY LINK_FLAGS
	" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
target_link_libraries(HomeDataModel PRIVATE "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" swiftFeatureFlags swiftFoundation swiftos)
add_dependencies(HomeDataModel swiftFeatureFlags swiftFoundation swiftos)

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(HomeAccessoryControlUI)

# Written in Swift only, so not built without a toolchain.
if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT)
	return()
endif()

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)
set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")

add_darling_swift_object(HomeAccessoryControlUI
	SOURCES swift/HomeAccessoryControlUI.swift
	MODULES Foundation CoreGraphics ObjectiveC
	MODULE_SUBDIR iOSSupport
	FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
		-Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap
		-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/Home/swift/shims/module.modulemap")

add_framework(HomeAccessoryControlUI
	IOSSUPPORT
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		${HomeAccessoryControlUI_OBJECT}

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
		CoreGraphics
		UIKitCore
)
set_target_properties(HomeAccessoryControlUI PROPERTIES LINKER_LANGUAGE C)
set_property(TARGET HomeAccessoryControlUI APPEND_STRING PROPERTY LINK_FLAGS
	" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
target_link_libraries(HomeAccessoryControlUI PRIVATE "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib")
foreach (module IN ITEMS Foundation CoreGraphics ObjectiveC)
	target_link_libraries(HomeAccessoryControlUI PRIVATE "$<TARGET_FILE:swift${module}>")
	add_dependencies(HomeAccessoryControlUI swift${module})
endforeach()

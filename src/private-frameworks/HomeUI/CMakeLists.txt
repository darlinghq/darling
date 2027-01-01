# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(HomeUI)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(HomeUI
	IOSSUPPORT
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/HomeUI.m

	DEPENDENCIES
		system
		objc
		Foundation
		UIKitCore
		OnBoardingKit_iOSSupport
		Home
		CoreGraphics
)

target_compile_options(HomeUI PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(HomeUI PRIVATE ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include)

# The Swift names that the Home application imports. They do nothing and log.
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET HomeDataModel)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(HomeUI
		SOURCES swift/HomeUI.swift
		MODULES Foundation ObjectiveC
		SUBDIR_MODULES iOSSupport/HomeDataModel iOSSupport/HomeAccessoryControlUI
		MODULE_SUBDIR iOSSupport
		# No autolinking: the shim header would add frameworks that are not linked here.
		FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/Home/swift/shims/module.modulemap"
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/HomeDataModel/swift/shims/module.modulemap")
	target_sources(HomeUI PRIVATE ${HomeUI_OBJECT})
	target_link_libraries(HomeUI PRIVATE HomeAccessoryControlUI)
	# Only its module is needed: nothing of it is referenced at link time.
	add_dependencies(HomeUI HomeDataModel)
	set_property(TARGET HomeUI APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(HomeUI PRIVATE "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib")
	foreach (module IN ITEMS Foundation ObjectiveC)
		target_link_libraries(HomeUI PRIVATE "$<TARGET_FILE:swift${module}>")
		add_dependencies(HomeUI swift${module})
	endforeach()
endif()

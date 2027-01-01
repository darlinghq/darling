# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(WorkflowKit)

remove_sdk_framework(WorkflowKit
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")
set(DARLING_LIB_64BIT_ONLY TRUE)

generate_sdk_framework(WorkflowKit
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/WorkflowKit"
	PRIVATE
)

add_framework(WorkflowKit
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/WorkflowKit.m

	DEPENDENCIES
		system
		objc
		Foundation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(WorkflowKit PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(WorkflowKit PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT
		AND TARGET ToolKit
		AND TARGET swiftCombine AND TARGET swiftFoundation
		AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(WorkflowKit
		SOURCES
			swift/WorkflowKitCore.swift
			swift/ActionDrawer.swift
		MODULES Combine Foundation ObjectiveC Darwin
		SUBDIR_MODULES ToolKit/ToolKit
		MODULE_SUBDIR WorkflowKit
		FLAGS -enable-library-evolution
			-Xcc "-I${CMAKE_CURRENT_SOURCE_DIR}/include"
			-Xcc "-I${CMAKE_CURRENT_SOURCE_DIR}/shim"
			-Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/shim/module.modulemap"
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap"
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	target_sources(WorkflowKit PRIVATE ${WorkflowKit_OBJECT})
	set_property(TARGET WorkflowKit APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(WorkflowKit PRIVATE
		ToolKit
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
	add_dependencies(WorkflowKit ToolKit)
	foreach (module IN ITEMS Combine Foundation ObjectiveC Darwin)
		target_link_libraries(WorkflowKit PRIVATE "$<TARGET_FILE:swift${module}>")
		add_dependencies(WorkflowKit swift${module})
	endforeach()
endif()

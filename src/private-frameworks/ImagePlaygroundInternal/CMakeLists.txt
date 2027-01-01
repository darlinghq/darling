# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2027 Darling Developers

project(ImagePlaygroundInternal)

set(ipi_modules Foundation ObjectiveC CoreGraphics Dispatch os Observation Combine
	UniformTypeIdentifiers CoreTransferable SwiftUI)
set(ipi_targets)
foreach (module IN LISTS ipi_modules)
	list(APPEND ipi_targets swift${module})
endforeach()
foreach (target IN LISTS ipi_targets)
	if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT OR NOT TARGET ${target})
		message(STATUS "Skipping ImagePlaygroundInternal.framework: requires 64-bit Swift toolchain and ${target}")
		return()
	endif()
endforeach()

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)
set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
# What importing the module SwiftUI needs; set where SwiftUI is built.
get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_SOURCE_DIR}" DEFINITION osui_swiftui_test_flags)

add_darling_swift_object(ImagePlaygroundInternal
	SOURCES
		src/Actions.swift
		src/Home.swift
		src/Settings.swift
		src/Unavailable.swift
		src/Values.swift
	MODULES ${ipi_modules}
	MODULE_SUBDIR ImagePlaygroundInternal
	FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
		-import-underlying-module
		-Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap
		-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/include/module.modulemap
		-Xcc -I${CMAKE_CURRENT_SOURCE_DIR}/include
		${swiftui_flags})

add_framework(ImagePlaygroundInternal
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		${ImagePlaygroundInternal_OBJECT}
		src/GPAppleConnectTokenProvider.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
)
target_compile_options(ImagePlaygroundInternal PRIVATE -fno-objc-arc)
set_target_properties(ImagePlaygroundInternal PROPERTIES LINKER_LANGUAGE C)
set_property(TARGET ImagePlaygroundInternal APPEND_STRING PROPERTY LINK_FLAGS
	" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
target_link_libraries(ImagePlaygroundInternal PRIVATE
	"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" "${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
# By file: the targets would also link the libraries that they link themselves.
foreach (target IN LISTS ipi_targets)
	target_link_libraries(ImagePlaygroundInternal PRIVATE "$<TARGET_FILE:${target}>")
	add_dependencies(ImagePlaygroundInternal ${target})
endforeach()
# SwiftUI's inlined environment lookup logs through its copy of swift-log.
if (TARGET OpenSwiftUILogging)
	target_link_libraries(ImagePlaygroundInternal PRIVATE "$<TARGET_FILE:OpenSwiftUILogging>")
	add_dependencies(ImagePlaygroundInternal OpenSwiftUILogging)
endif()
# Linked by file, SwiftUI does not pass on where the libraries that it re-exports are in the build directory.
target_link_options(ImagePlaygroundInternal PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")

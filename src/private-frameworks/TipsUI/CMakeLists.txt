# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2027 Darling Developers

project(TipsUI)

set(tipsui_modules Foundation ObjectiveC CoreGraphics CoreMedia Dispatch os Observation Combine AppKit QuartzCore
	AVFoundation AppIntents SwiftUI)
set(tipsui_targets swiftTipsCore PegasusAPI)
foreach (module IN LISTS tipsui_modules)
	list(APPEND tipsui_targets swift${module})
endforeach()
foreach (target IN LISTS tipsui_targets)
	if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT OR NOT TARGET ${target})
		message(STATUS "Skipping TipsUI.framework: requires 64-bit Swift toolchain and ${target}")
		return()
	endif()
endforeach()

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)
set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
# What importing the module SwiftUI needs; set where SwiftUI is built.
get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_SOURCE_DIR}" DEFINITION osui_swiftui_test_flags)

add_darling_swift_object(TipsUI
	SOURCES
		src/Messages.swift
		src/Models.swift
		src/Search.swift
		src/Views.swift
	MODULES ${tipsui_modules} TipsCore
	MODULE_SUBDIR TipsUI
	SUBDIR_MODULES PegasusAPI/PegasusAPI
	FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
		-Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap
		-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/../TipsCore/include/module.modulemap
		-Xcc -I${CMAKE_CURRENT_SOURCE_DIR}/../TipsCore/include
		${swiftui_flags})

add_framework(TipsUI
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		${TipsUI_OBJECT}
		src/TPSImageAssetController.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
		CoreGraphics
		CoreMedia
		AppKit
		QuartzCore
		AVFoundation
)
target_compile_options(TipsUI PRIVATE -fno-objc-arc)
set_target_properties(TipsUI PROPERTIES LINKER_LANGUAGE C)
set_property(TARGET TipsUI APPEND_STRING PROPERTY LINK_FLAGS
	" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
target_link_libraries(TipsUI PRIVATE
	"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" "${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib"
	PegasusAPI)
# By file: the targets would also link the libraries that they link themselves.
foreach (target IN LISTS tipsui_targets)
	if (NOT target STREQUAL PegasusAPI)
		target_link_libraries(TipsUI PRIVATE "$<TARGET_FILE:${target}>")
	endif()
	add_dependencies(TipsUI ${target})
endforeach()
# SwiftUI's inlined environment lookup logs through its copy of swift-log.
if (TARGET OpenSwiftUILogging)
	target_link_libraries(TipsUI PRIVATE "$<TARGET_FILE:OpenSwiftUILogging>")
	add_dependencies(TipsUI OpenSwiftUILogging)
endif()
# Linked by file, SwiftUI does not pass on where the libraries that it re-exports are in the build directory.
target_link_options(TipsUI PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")

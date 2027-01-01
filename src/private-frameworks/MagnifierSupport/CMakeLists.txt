# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2027 Darling Developers

project(MagnifierSupport)

# The library of the Magnifier application. The application takes its scene and its delegate from it, both Swift, so
# without a toolchain nothing is built.
if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT OR NOT TARGET swiftSwiftUI OR NOT TARGET swiftCombine
		OR NOT TARGET swiftAVFoundation OR NOT TARGET swiftAppKit OR NOT TARGET swiftFoundation
		OR NOT TARGET swiftCoreGraphics OR NOT TARGET swiftObjectiveC OR NOT TARGET swiftDarwin
		OR NOT TARGET swiftDispatch)
	message(STATUS "Skipping MagnifierSupport.framework: requires a 64-bit Swift toolchain, SwiftUI and AVFoundation")
	return()
endif()

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)
set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_SOURCE_DIR}" DEFINITION osui_swiftui_test_flags)
set(magnifiersupport_modules SwiftUI Combine AVFoundation AppKit Foundation CoreGraphics ObjectiveC Darwin Dispatch)

add_darling_swift_object(MagnifierSupport
	SOURCES
		swift/CompositionRoot.swift
		swift/MyAppDelegate.swift
	MODULES ${magnifiersupport_modules}
	MODULE_SUBDIR MagnifierSupport
	FLAGS ${swiftui_flags}
		-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap"
		-disable-cross-import-overlays -enable-library-evolution
		-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)

add_framework(MagnifierSupport
	PRIVATE
	CURRENT_VERSION
	VERSION "A"

	SOURCES
		${MagnifierSupport_OBJECT}
		src/MagnifierObjc.m

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit
		AVFoundation
		AVFAudio # re-exported by AVFoundation
)
target_compile_options(MagnifierSupport PRIVATE -fvisibility=hidden -fno-objc-arc)
set_target_properties(MagnifierSupport PROPERTIES LINKER_LANGUAGE C)
set_property(TARGET MagnifierSupport APPEND_STRING PROPERTY LINK_FLAGS
	" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
target_link_libraries(MagnifierSupport PRIVATE
	"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
	"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
foreach (module IN LISTS magnifiersupport_modules)
	target_link_libraries(MagnifierSupport PRIVATE "$<TARGET_FILE:swift${module}>")
	add_dependencies(MagnifierSupport swift${module})
endforeach()
target_link_options(MagnifierSupport PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(AppStoreKit)

if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT OR NOT TARGET swiftAppKit OR NOT TARGET swiftSwiftUI
		OR NOT TARGET swiftAppState OR NOT TARGET swiftFeatureFlags)
	return()
endif()

# The Swift declarations are generated from the names that the App Store imports and the bodies in hand/.
# generator/show.py prints the result.
set(demangler "${SWIFT_TOOLCHAIN_USR}/bin/swift-demangle")
if (NOT EXISTS "${demangler}")
	message(FATAL_ERROR "AppStoreKit: its sources are generated with the Swift toolchain's swift-demangle, which is not at "
		"${demangler}. Use a Swift toolchain that has it.")
endif()
find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(generator "${CMAKE_CURRENT_SOURCE_DIR}/generator")
set(generated "${CMAKE_CURRENT_BINARY_DIR}/generated/AppStoreKit.swift")
file(GLOB hand CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/hand/*.swift")
add_custom_command(OUTPUT "${generated}"
	BYPRODUCTS "${CMAKE_CURRENT_BINARY_DIR}/generated/UNDECIDED.tsv"
	COMMAND "${Python3_EXECUTABLE}" -B "${generator}/generate.py" --names "${generator}/names.txt"
		--hand "${CMAKE_CURRENT_SOURCE_DIR}/hand" --demangler "${demangler}" --out "${CMAKE_CURRENT_BINARY_DIR}/generated"
	DEPENDS "${generator}/generate.py" "${generator}/model.py" "${generator}/layout.py" "${generator}/tables.py"
		"${generator}/demangle.py" "${generator}/names.txt" "${generator}/protocol-sizes.txt" ${hand}
	COMMENT "Generating the Swift declarations of AppStoreKit"
	VERBATIM)
# One target makes the file, so that the compiles for the two architectures don't make it at the same time.
add_custom_target(AppStoreKit_generated DEPENDS "${generated}")

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)
set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_SOURCE_DIR}" DEFINITION osui_swiftui_test_flags)

set(modulemaps)
foreach(map AppStoreKit/swift/shims JetEngine/swift/shims JetUI/swift/shims GameCenterUI/swift/shims
		AppleMediaServicesUI/swift/shims AppleMediaServices/swift/shims FeatureFlags/shim)
	list(APPEND modulemaps -Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/../${map}/module.modulemap")
endforeach()

add_darling_swift_object(AppStoreKit
	SOURCES
		"${generated}"
		swift/Support.swift
	MODULES Foundation CoreGraphics ObjectiveC Dispatch AppKit AVFoundation QuartzCore SwiftUI Combine AppState FeatureFlags
	SUBDIR_MODULES JetEngine/JetEngine JetUI/JetUI GameCenterUI/GameCenterUI AppleMediaServicesUI/AppleMediaServicesUI
	MODULE_SUBDIR AppStoreKit
	# No name shows the superclasses, so every member of a class checks the object it is given: generator/guard.py.
	IR_FILTER "${Python3_EXECUTABLE}" -B "${generator}/guard.py" --demangler "${demangler}" --names "${generator}/names.txt"
	IR_FILTER_DEPENDS "${generator}/guard.py" "${generator}/tables.py" "${generator}/names.txt"
	# No autolinking: the framework names its Swift libraries below.
	FLAGS ${modulemaps}
		-Xcc "-I${CMAKE_CURRENT_SOURCE_DIR}/../AppleMediaServices/swift/shims"
		${swiftui_flags}
		-enable-library-evolution -Xfrontend -disable-all-autolinking
		# Merged, equal members of two classes are one: guard.py.
		-Xfrontend -disable-llvm-merge-functions-pass -Xfrontend -disable-force-load-symbols)

add_framework(AppStoreKit
	PRIVATE
	CURRENT_VERSION
	VERSION A
	SOURCES
		src/ASKGuard.c
		src/ASKObjC.m
		${AppStoreKit_OBJECT}
	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
		CoreGraphics
		AppKit
		QuartzCore
)
set_target_properties(AppStoreKit PROPERTIES LINKER_LANGUAGE C)
set_property(TARGET AppStoreKit APPEND_STRING PROPERTY LINK_FLAGS " \"-Wl,-alias_list,${generator}/aliases.txt\"")
set_property(TARGET AppStoreKit APPEND PROPERTY LINK_DEPENDS "${generator}/aliases.txt")
set_property(TARGET AppStoreKit APPEND_STRING PROPERTY LINK_FLAGS
	" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
# By file: the targets would also link the libraries that the overlays link.
set(swift_libraries)
foreach(overlay Foundation CoreGraphics ObjectiveC Dispatch AppKit AVFoundation QuartzCore SwiftUI Combine AppState FeatureFlags)
	list(APPEND swift_libraries "$<TARGET_FILE:swift${overlay}>")
	add_dependencies(AppStoreKit swift${overlay})
endforeach()
target_link_libraries(AppStoreKit PRIVATE
	"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
	"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib"
	${swift_libraries}
	"$<TARGET_FILE:JetEngine>" "$<TARGET_FILE:JetUI>" "$<TARGET_FILE:GameCenterUI>" "$<TARGET_FILE:AppleMediaServicesUI>")
target_link_options(AppStoreKit PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")
add_dependencies(AppStoreKit AppStoreKit_generated JetEngine JetUI GameCenterUI AppleMediaServicesUI)

# A later edit must not drop a name unseen.
find_program(AppStoreKit_NM NAMES llvm-nm HINTS "${SWIFT_TOOLCHAIN_USR}/bin")
if (NOT AppStoreKit_NM)
	message(FATAL_ERROR "AppStoreKit: its export check needs llvm-nm, which the Swift toolchain at ${SWIFT_TOOLCHAIN_USR} has.")
endif()
add_test(NAME appstorekit_exports
	COMMAND "${Python3_EXECUTABLE}" -B "${generator}/compare.py" "${generator}/names.txt" "$<TARGET_FILE:AppStoreKit>"
		--llvm-nm "${AppStoreKit_NM}")
# On the host: a caller that believes two classes related must stop, and a real subclass must not.
add_test(NAME appstorekit_guard
	COMMAND "${Python3_EXECUTABLE}" -B "${generator}/test_guard.py" --toolchain "${SWIFT_TOOLCHAIN_USR}")

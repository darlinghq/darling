# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(ScreenSharingUI)

remove_sdk_framework(ScreenSharingUI
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(ScreenSharingUI
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/ScreenSharingUI"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(ScreenSharingUI
	CURRENT_VERSION
	PRIVATE
	PARENT ScreenSharing
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/ScreenSharingUI.m

	DEPENDENCIES
		system
		objc
		Foundation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)
# Darling has no ScreenSharing itself yet, which would install this link.
InstallSymlink(A "${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/PrivateFrameworks/ScreenSharing.framework/Versions/Current")

target_compile_options(ScreenSharingUI PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(ScreenSharingUI PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# The Swift API is part of the framework, as on macOS.
if (TARGET swiftSwiftUI)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	# What importing the module SwiftUI needs; set where SwiftUI is built.
	get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_SOURCE_DIR}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(ScreenSharingUI
		SOURCES
			swift/ScreenSharingUI.swift
		MODULES SwiftUI AppKit Foundation
		MODULE_SUBDIR ScreenSharingUI
		# No library evolution: Screen Sharing uses the layout of the types.
		FLAGS -Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/swift/shims/module.modulemap" -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols ${swiftui_flags})
	target_sources(ScreenSharingUI PRIVATE ${ScreenSharingUI_OBJECT})
	set_property(TARGET ScreenSharingUI APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(ScreenSharingUI PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" "${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib"
		AppKit CoreGraphics)
	# By file: the targets would also link the libraries that they link themselves.
	foreach (module IN ITEMS Foundation ObjectiveC AppKit SwiftUI)
		target_link_libraries(ScreenSharingUI PRIVATE "$<TARGET_FILE:swift${module}>")
		add_dependencies(ScreenSharingUI swift${module})
	endforeach()
	# Linked by file, SwiftUI does not pass on where the libraries that it re-exports are in the build directory.
	target_link_options(ScreenSharingUI PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")
endif()

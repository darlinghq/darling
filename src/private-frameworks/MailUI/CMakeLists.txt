# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(MailUI)

remove_sdk_framework(MailUI
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(MailUI
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/MailUI"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(MailUI
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/MailUI.m
		src/MailUIAppKit.m

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit
		MailSupport
		OnBoardingKit
		WebKit

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(MailUI PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(MailUI PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/MailSupport/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/OnBoardingKit/include"
)

# The Swift API is part of the framework, as on macOS. It takes SwiftUI views and AppIntents types.
if (TARGET swiftSwiftUI AND TARGET swiftAppIntents AND TARGET swiftCoreLocation)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	# What importing the module SwiftUI needs; set where SwiftUI is built.
	get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_SOURCE_DIR}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(MailUI
		SOURCES
			swift/Entities.swift
			swift/Looks.swift
			swift/Query.swift
			swift/SearchItems.swift
			swift/Services.swift
			swift/Text.swift
			swift/Views.swift
		MODULES SwiftUI AppIntents AppKit CoreLocation Foundation os
		SUBDIR_MODULES EmailDaemon/EmailDaemon
		MODULE_SUBDIR MailUI
		FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/swift/shims/module.modulemap"
			-Xcc "-fmodule-map-file=${CMAKE_SOURCE_DIR}/src/private-frameworks/EmailDaemon/swift/shims/module.modulemap" ${swiftui_flags})
	target_sources(MailUI PRIVATE ${MailUI_OBJECT})
	set_property(TARGET MailUI APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(MailUI PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" "${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib"
		CoreGraphics CoreLocation CoreSpotlight EmailCore EmailDaemon EmailFoundation)
	# By file: the targets would also link the libraries that they link themselves.
	foreach (module IN ITEMS Foundation ObjectiveC UniformTypeIdentifiers os CoreLocation AppKit SwiftUI AppIntents)
		target_link_libraries(MailUI PRIVATE "$<TARGET_FILE:swift${module}>")
		add_dependencies(MailUI swift${module})
	endforeach()
	# Linked by file, SwiftUI does not pass on where the libraries that it re-exports are in the build directory.
	target_link_options(MailUI PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")
endif()

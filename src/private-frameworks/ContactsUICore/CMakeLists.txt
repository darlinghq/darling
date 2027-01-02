# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(ContactsUICore)

remove_sdk_framework(ContactsUICore
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "3683.255.31")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(ContactsUICore
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/ContactsUICore"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(ContactsUICore
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/ContactsUICore.m

	DEPENDENCIES
		system
		objc
		Foundation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(ContactsUICore PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(ContactsUICore PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# The Swift API is part of the framework, as on macOS.
if (TARGET swiftSwiftUI AND TARGET swiftAppIntents AND TARGET swiftContacts)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	# What importing the module SwiftUI needs; set where SwiftUI is built.
	get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_SOURCE_DIR}" DEFINITION osui_swiftui_test_flags)
	add_darling_swift_object(ContactsUICore
		SOURCES
			swift/AvatarView.swift
			swift/ContactEntity.swift
		MODULES SwiftUI AppIntents AppKit Contacts Foundation
		MODULE_SUBDIR ContactsUICore
		FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols ${swiftui_flags})
	target_sources(ContactsUICore PRIVATE ${ContactsUICore_OBJECT})
	set_property(TARGET ContactsUICore APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(ContactsUICore PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" "${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib"
		AppKit Contacts CoreGraphics)
	# By file: the targets would also link the libraries that they link themselves.
	foreach (module IN ITEMS Foundation ObjectiveC AppKit SwiftUI AppIntents)
		target_link_libraries(ContactsUICore PRIVATE "$<TARGET_FILE:swift${module}>")
		add_dependencies(ContactsUICore swift${module})
	endforeach()
	# The Contacts overlay is imported but not linked. Its module still has to be made first, which the Makefile
	# generators see only from a dependency on its target.
	add_dependencies(ContactsUICore swiftContacts)
	# Linked by file, SwiftUI does not pass on where the libraries that it re-exports are in the build directory.
	target_link_options(ContactsUICore PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")
endif()

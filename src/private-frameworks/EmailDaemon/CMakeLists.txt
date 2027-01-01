# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(EmailDaemon)

remove_sdk_framework(EmailDaemon
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(EmailDaemon
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/EmailDaemon"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(EmailDaemon
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/EmailDaemon.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreData
		Email

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(EmailDaemon PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(EmailDaemon PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/Email/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/EmailFoundation/include"
	"${CMAKE_SOURCE_DIR}/src/private-frameworks/AppleAccount/include"
)

# The Swift API is part of the framework, as on macOS.
if (TARGET swiftFoundation)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(EmailDaemon
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/swift/MailMessageEntityID.swift"
		MODULES Foundation
		MODULE_SUBDIR EmailDaemon
		FLAGS -Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/swift/shims/module.modulemap"
			-enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	target_sources(EmailDaemon PRIVATE ${EmailDaemon_OBJECT})
	set_property(TARGET EmailDaemon APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	# By file: the target would also link the libraries that swiftFoundation links.
	target_link_libraries(EmailDaemon PRIVATE "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" "$<TARGET_FILE:swiftFoundation>")
	add_dependencies(EmailDaemon swiftFoundation)
endif()

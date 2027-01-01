# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(AppleMediaServicesUI)

remove_sdk_framework(AppleMediaServicesUI
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(AppleMediaServicesUI
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AppleMediaServicesUI"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(AppleMediaServicesUI
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/AppleMediaServicesUI.m

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(AppleMediaServicesUI PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(AppleMediaServicesUI PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

# The Swift API is part of the framework, as on macOS.
if (TARGET swiftAppKit)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(AppleMediaServicesUI
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/swift/Review.swift"
		MODULES AppKit Foundation
		MODULE_SUBDIR AppleMediaServicesUI
		# No autolinking: AppKit's headers mention many more libraries.
		FLAGS -Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/swift/shims/module.modulemap"
			-Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/../AppleMediaServices/swift/shims/module.modulemap"
			-Xcc "-I${CMAKE_CURRENT_SOURCE_DIR}/../AppleMediaServices/swift/shims"
			-enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	target_sources(AppleMediaServicesUI PRIVATE ${AppleMediaServicesUI_OBJECT})
	set_property(TARGET AppleMediaServicesUI APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	# By file: the target would also link the libraries that swiftFoundation links.
	target_link_libraries(AppleMediaServicesUI PRIVATE "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib" "$<TARGET_FILE:swiftFoundation>")
	add_dependencies(AppleMediaServicesUI swiftFoundation swiftAppKit)
endif()

add_subdirectory(iOSSupport)

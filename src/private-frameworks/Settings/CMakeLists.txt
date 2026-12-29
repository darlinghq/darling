project(Settings)

remove_sdk_framework(Settings
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(Settings
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/Settings"
	PRIVATE
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftSwiftUI)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")
	get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_RUNTIME_DIR}" DEFINITION osui_swiftui_test_flags)

	add_darling_swift_library(Settings
		PRIVATE_FRAMEWORK
		SOURCES
			src/Data.swift
			src/AEDescCodable.swift
			src/Extension.swift
			src/Host.swift
		MODULES
			SwiftUI
			AppKit
			Foundation
			os
		FLAGS
			${swiftui_flags}
			-Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/shims/module.modulemap
			-Xcc -I${DARLING_TOP_DIRECTORY}/src/private-frameworks/IconServices/include
		LIBRARIES AppKit CoreServices Foundation IconServices
	)
else()
	add_framework(Settings
		FAT
		CURRENT_VERSION
		PRIVATE
		VERSION ${FRAMEWORK_VERSION}

		SOURCES
			src/Settings.c

		DEPENDENCIES
			system
	)
endif()

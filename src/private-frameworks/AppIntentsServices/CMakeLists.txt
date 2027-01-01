project(AppIntentsServices)

remove_sdk_framework(AppIntentsServices
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(AppIntentsServices
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AppIntentsServices"
	PRIVATE
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

	add_darling_swift_library(AppIntentsServices
		PRIVATE_FRAMEWORK
		SOURCES src/AppIntentsServices.swift
		MODULES Foundation
		FLAGS
			-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/shims/module.modulemap
			-Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
		LIBRARIES Foundation LinkMetadata
	)
else()
	add_framework(AppIntentsServices
		CURRENT_VERSION
		PRIVATE
		VERSION ${FRAMEWORK_VERSION}

		SOURCES
			src/AppIntentsServices.c

		DEPENDENCIES
			system
	)
endif()

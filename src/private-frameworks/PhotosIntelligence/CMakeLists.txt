project(PhotosIntelligence)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

# The Swift half needs the toolchain; without it the framework has its Objective-C name only.
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
	set(DARLING_SWIFT_STDLIB_MODULES "${CMAKE_SOURCE_DIR}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${CMAKE_SOURCE_DIR}/src/external/swift")

	add_darling_swift_library(PhotosIntelligence
		PRIVATE_FRAMEWORK
		SOURCES src/MemoryLaunchType.swift
		LINK_FLAGS
			"\"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\""
		NATIVE_SOURCES src/PhotosIntelligence.m
		NATIVE_FLAGS -fno-objc-arc
		LIBRARIES Foundation
	)
else()
	add_framework(PhotosIntelligence
		CURRENT_VERSION
		PRIVATE
		VERSION "A"

		SOURCES
			src/PhotosIntelligence.m

		DEPENDENCIES
			system
			objc
			Foundation
	)

	target_compile_options(PhotosIntelligence PRIVATE -fno-objc-arc)
endif()

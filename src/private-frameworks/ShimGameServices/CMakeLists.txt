project(ShimGameServices)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT)
	return()
endif()
set(DARLING_SWIFT_STDLIB_MODULES "${CMAKE_SOURCE_DIR}/src/external/swift/stdlib-modules")
set(DARLING_SWIFT_RUNTIME_DIR "${CMAKE_SOURCE_DIR}/src/external/swift")

add_darling_swift_library(ShimGameServices
	PRIVATE_FRAMEWORK
	SOURCES src/ShimGameServices.swift
	MODULES GameServices
	LINK_FLAGS
		"\"-Wl,-L,${CMAKE_BINARY_DIR}/src/private-frameworks/GameServices\""
)

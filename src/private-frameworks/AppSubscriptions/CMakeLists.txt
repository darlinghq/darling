project(AppSubscriptions)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT)
	return()
endif()
set(DARLING_SWIFT_STDLIB_MODULES "${CMAKE_SOURCE_DIR}/src/external/swift/stdlib-modules")
set(DARLING_SWIFT_RUNTIME_DIR "${CMAKE_SOURCE_DIR}/src/external/swift")

add_darling_swift_library(AppSubscriptions
	PRIVATE_FRAMEWORK
	SOURCES src/AppSubscriptions.swift
	MODULES AppAnalytics Foundation
	FLAGS
		-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/external/swift/overlays/shims/overlay-shims.modulemap
	LINK_FLAGS
		"\"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\""
		"-Wl,-L,${CMAKE_BINARY_DIR}/src/private-frameworks/AppAnalytics"
	LIBRARIES Foundation
)

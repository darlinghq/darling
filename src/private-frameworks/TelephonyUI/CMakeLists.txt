project(TelephonyUI)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT)
	return()
endif()
set(DARLING_SWIFT_STDLIB_MODULES "${CMAKE_SOURCE_DIR}/src/external/swift/stdlib-modules")
set(DARLING_SWIFT_RUNTIME_DIR "${CMAKE_SOURCE_DIR}/src/external/swift")

# Mac Catalyst applications look for it under /System/iOSSupport.
add_darling_swift_library(TelephonyUI
	PRIVATE_FRAMEWORK
	INSTALL_NAME /System/iOSSupport/System/Library/PrivateFrameworks/TelephonyUI.framework/Versions/A/TelephonyUI
	SOURCES src/TaskQueue.swift
	MODULES Foundation
	FLAGS
		-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/external/swift/overlays/shims/overlay-shims.modulemap
	LINK_FLAGS
		"\"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\""
	LIBRARIES Foundation
)

project(UniversalDrag)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT)
	return()
endif()
set(DARLING_SWIFT_STDLIB_MODULES "${CMAKE_SOURCE_DIR}/src/external/swift/stdlib-modules")
set(DARLING_SWIFT_RUNTIME_DIR "${CMAKE_SOURCE_DIR}/src/external/swift")

add_darling_swift_library(UniversalDrag
	PRIVATE_FRAMEWORK
	SOURCES src/UniversalDrag.swift
	MODULES Foundation CoreGraphics
	FLAGS
		-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/shims/module.modulemap
		-Xcc -fmodule-map-file=${CMAKE_SOURCE_DIR}/src/external/swift/overlays/shims/overlay-shims.modulemap
	LIBRARIES Foundation CoreGraphics
)

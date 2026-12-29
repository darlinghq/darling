project(DeclaredAgeRange)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftAppKit AND TARGET swiftFoundation AND TARGET AppKit)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

	add_darling_swift_library(DeclaredAgeRange
		FRAMEWORK
		SOURCES
			src/DeclaredAgeRange.swift
		MODULES
			AppKit
			Foundation
			ObjectiveC
			Darwin
		FLAGS
			-Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
		LIBRARIES
			AppKit
			Foundation
	)

	install(FILES Info.plist
		DESTINATION libexec/darling/System/Library/Frameworks/DeclaredAgeRange.framework/Versions/A/Resources
	)
	InstallSymlink("Versions/Current/Resources"
		"${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/DeclaredAgeRange.framework/Resources"
	)
elseif (NOT SWIFT_TOOLCHAIN_FOUND)
	message(STATUS "Skipping DeclaredAgeRange.framework: no Swift toolchain")
endif()

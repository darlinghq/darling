project(MusicKit)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

	add_darling_swift_library(MusicKit
		FRAMEWORK
		SOURCES
			src/MusicAuthorization.swift
	)

	install(FILES Info.plist
		DESTINATION libexec/darling/System/Library/Frameworks/MusicKit.framework/Versions/A/Resources
	)
	InstallSymlink("Versions/Current/Resources"
		"${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/MusicKit.framework/Resources"
	)
elseif (NOT SWIFT_TOOLCHAIN_FOUND)
	message(STATUS "Skipping MusicKit.framework: no Swift toolchain")
endif()

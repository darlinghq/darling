project(ImmersiveMediaSupport)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

	add_darling_swift_library(ImmersiveMediaSupport
		FRAMEWORK
		SOURCES
			src/ImmersiveMediaSupport.swift
		MODULES
			CoreMedia
			Foundation
			QuartzCore
			ObjectiveC
			Darwin
		FLAGS
			-Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
		LINK_FLAGS
			"\"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\""
	)
	# The SDK's headers import AVFoundation, whose overlay the compile takes only if it is built by then.
	if (TARGET swiftAVFoundation)
		add_dependencies(swiftImmersiveMediaSupport swiftAVFoundation)
	endif()

	install(FILES Info.plist
		DESTINATION libexec/darling/System/Library/Frameworks/ImmersiveMediaSupport.framework/Versions/A/Resources
	)
	InstallSymlink("Versions/Current/Resources"
		"${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/ImmersiveMediaSupport.framework/Resources"
	)
elseif (NOT SWIFT_TOOLCHAIN_FOUND)
	message(STATUS "Skipping ImmersiveMediaSupport.framework: no Swift toolchain")
endif()

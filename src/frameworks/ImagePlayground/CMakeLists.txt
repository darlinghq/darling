project(ImagePlayground)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

# One of the concepts is a PencilKit drawing. Its Swift type is part of the PencilKit framework.
if (TARGET swiftAppKit AND TARGET PencilKit)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

	add_darling_swift_library(ImagePlayground
		FRAMEWORK
		SOURCES
			src/ImagePlayground.swift
			src/ImagePlaygroundViewController.swift
		MODULES
			PencilKit
			AppKit
			Foundation
			CoreGraphics
			os
			ObjectiveC
			Darwin
		FLAGS
			-Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
		LINK_FLAGS
			"\"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\""
		LIBRARIES
			PencilKit
			AppKit
			CoreGraphics
			Foundation
			ImageIO
	)

	install(FILES Info.plist
		DESTINATION libexec/darling/System/Library/Frameworks/ImagePlayground.framework/Versions/A/Resources
	)
	InstallSymlink("Versions/Current/Resources"
		"${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/ImagePlayground.framework/Resources"
	)
elseif (NOT SWIFT_TOOLCHAIN_FOUND)
	message(STATUS "Skipping ImagePlayground.framework: no Swift toolchain")
endif()

project(PaperKit)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

	# The view controller needs the Swift overlay of AppKit.
	set(view_sources)
	set(view_modules)
	set(view_libraries)
	if (TARGET swiftAppKit)
		set(view_sources src/PaperViewController.swift)
		set(view_modules AppKit)
		set(view_libraries AppKit)
	endif()

	add_darling_swift_library(PaperKit
		FRAMEWORK
		SOURCES
			src/PaperKit.swift
			${view_sources}
		MODULES
			Foundation
			CoreGraphics
			ObjectiveC
			Darwin
			${view_modules}
		LIBRARIES
			${view_libraries}
		FLAGS
			-Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
		LINK_FLAGS
			"\"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\""
	)

	install(FILES Info.plist
		DESTINATION libexec/darling/System/Library/Frameworks/PaperKit.framework/Versions/A/Resources
	)
	InstallSymlink("Versions/Current/Resources"
		"${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/PaperKit.framework/Resources"
	)
elseif (NOT SWIFT_TOOLCHAIN_FOUND)
	message(STATUS "Skipping PaperKit.framework: no Swift toolchain")
endif()

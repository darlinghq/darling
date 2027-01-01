project(_AppIntents_AppKit)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

# Whoever supplies swiftAppIntents, its module has to have EntityIdentifier.
if (TARGET swiftAppIntents AND TARGET swiftAppKit)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

	add_darling_swift_library(_AppIntents_AppKit
		FRAMEWORK
		SOURCES
			src/NSView.swift
			src/Annotations.swift
			src/Image.swift
		MODULES
			AppIntents
			AppKit
			Foundation
			ObjectiveC
			Darwin
		FLAGS
			-disable-cross-import-overlays
			-Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
		LINK_FLAGS
			"\"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\""
			"\"-Wl,-L,${CMAKE_BINARY_DIR}/src/frameworks/AppIntents\""
		LIBRARIES
			AppKit
			Foundation
	)

	# With -enable-cross-import-overlays, the compiler imports this module by itself where a source of this build
	# imports both AppIntents and AppKit.
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		configure_file(AppKit.swiftoverlay
			"${DARLING_SWIFT_MODULE_DIR}/${arch}/AppIntents.swiftcrossimport/AppKit.swiftoverlay" COPYONLY)
	endforeach ()

	install(FILES Info.plist
		DESTINATION libexec/darling/System/Library/Frameworks/_AppIntents_AppKit.framework/Versions/A/Resources
	)
	InstallSymlink("Versions/Current/Resources"
		"${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/_AppIntents_AppKit.framework/Resources"
	)
elseif (NOT SWIFT_TOOLCHAIN_FOUND)
	message(STATUS "Skipping _AppIntents_AppKit.framework: no Swift toolchain")
endif()

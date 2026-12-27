project(_GeoToolbox_AppIntents)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

if (TARGET swiftAppIntents AND TARGET swiftGeoToolbox)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

	add_darling_swift_library(_GeoToolbox_AppIntents
		FRAMEWORK
		SOURCES
			src/PlaceDescriptor.swift
		MODULES
			AppIntents
			CoreLocation
			Foundation
			GeoToolbox
			ObjectiveC
			Darwin
		FLAGS
			-disable-cross-import-overlays
			-Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
		LINK_FLAGS
			"\"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\""
			"\"-Wl,-L,${CMAKE_BINARY_DIR}/src/frameworks/AppIntents\""
			"\"-Wl,-L,${CMAKE_BINARY_DIR}/src/frameworks/GeoToolbox\""
		LIBRARIES
			CoreLocation
			Foundation
	)

	# With -enable-cross-import-overlays, the compiler imports this module by itself where a source of this build
	# imports both GeoToolbox and AppIntents.
	foreach (arch IN LISTS DARLING_ARCHS_64BIT)
		configure_file(AppIntents.swiftoverlay
			"${DARLING_SWIFT_MODULE_DIR}/${arch}/GeoToolbox.swiftcrossimport/AppIntents.swiftoverlay" COPYONLY)
	endforeach ()

	install(FILES Info.plist
		DESTINATION libexec/darling/System/Library/Frameworks/_GeoToolbox_AppIntents.framework/Versions/A/Resources
	)
	InstallSymlink("Versions/Current/Resources"
		"${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/_GeoToolbox_AppIntents.framework/Resources"
	)
elseif (NOT SWIFT_TOOLCHAIN_FOUND)
	message(STATUS "Skipping _GeoToolbox_AppIntents.framework: no Swift toolchain")
endif()

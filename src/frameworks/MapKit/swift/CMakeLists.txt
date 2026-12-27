project(MapKitSwift)

# The Swift API that takes types of GeoToolbox. As on macOS, it is part of libswiftMapKit. That library is declared in
# src/external/swift, before GeoToolbox, so the object is added to it here. The object is compiled as a module MapKit
# of its own, with -import-underlying-module, so that it does not depend on the library's module: the library waits for
# this object, and that would be a cycle. The module goes to a subdirectory, where it does not replace the library's.
if (TARGET swiftMapKit AND TARGET swiftGeoToolbox)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	add_darling_swift_object(MapKit
		SOURCES MKMapItemRequest.swift
		MODULES CoreLocation Foundation GeoToolbox
		MODULE_SUBDIR MapKitPlaces
		FLAGS -import-underlying-module -enable-library-evolution -module-link-name swiftMapKit
			-Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/module.modulemap)
	add_custom_target(MapKitPlaces DEPENDS ${MapKit_OBJECT})
	add_dependencies(MapKitPlaces swiftCoreLocation swiftFoundation swiftGeoToolbox)
	add_dependencies(swiftMapKit MapKitPlaces)
	target_link_libraries(swiftMapKit swiftGeoToolbox)
	set_property(TARGET swiftMapKit APPEND PROPERTY LINK_DEPENDS ${MapKit_OBJECT})
	set_property(TARGET swiftMapKit APPEND_STRING PROPERTY LINK_FLAGS
		" \"${MapKit_OBJECT}\" -Wl,-L,\"${CMAKE_BINARY_DIR}/src/frameworks/GeoToolbox\"")
	darling_iossupport_swift_alias(libswiftMapKit.dylib)
endif()

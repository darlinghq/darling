project(_MapKit_SwiftUI)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

if (NOT TARGET swiftMapKit OR NOT TARGET swiftSwiftUI)
	return()
endif()
set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_SWIFT_SOURCE_DIR}")
# What importing the module SwiftUI needs; set where SwiftUI is built.
get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_SOURCE_DIR}" DEFINITION osui_swiftui_test_flags)
# The ids of a ForEach and dependOnAllValues() have package access.
list(APPEND swiftui_flags -package-name darling_private_swiftui)
set(mapkit_swiftui_sources)
foreach (source IN ITEMS Content ForEach Map MapHost Marks Shapes Style StylePicker Values)
	list(APPEND mapkit_swiftui_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/${source}.swift")
endforeach()

add_darling_swift_library(_MapKit_SwiftUI
	FRAMEWORK
	SOURCES
		${mapkit_swiftui_sources}
	MODULES
		MapKit
		CoreLocation
		SwiftUI
		AppKit
		Foundation
	FLAGS
		${swiftui_flags}
		-disable-cross-import-overlays
	LINK_FLAGS
		"\"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\""
	LIBRARIES
		MapKit
		CoreLocation
		AppKit
		Foundation
)

# With -enable-cross-import-overlays, the compiler imports this module by itself where a source of this build imports
# both MapKit and SwiftUI.
foreach (arch IN LISTS DARLING_ARCHS_64BIT)
	configure_file(SwiftUI.swiftoverlay
		"${DARLING_SWIFT_MODULE_DIR}/${arch}/MapKit.swiftcrossimport/SwiftUI.swiftoverlay" COPYONLY)
endforeach ()

install(FILES Info.plist
	DESTINATION libexec/darling/System/Library/Frameworks/_MapKit_SwiftUI.framework/Versions/A/Resources
)
InstallSymlink("Versions/Current/Resources"
	"${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/_MapKit_SwiftUI.framework/Resources"
)

if (TARGET swiftSwiftUI_iOSSupport AND TARGET MapKit_iOSSupport)
	add_subdirectory(iOSSupport)
endif()

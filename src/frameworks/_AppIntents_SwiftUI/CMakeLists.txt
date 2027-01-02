project(_AppIntents_SwiftUI)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

# Whoever supplies swiftAppIntents, its module has to have AppEntityVisualState.
if (NOT TARGET swiftAppIntents OR NOT TARGET swiftSwiftUI)
	return()
endif()
set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_SWIFT_SOURCE_DIR}")
# What importing the module SwiftUI needs; set where SwiftUI is built.
get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_SOURCE_DIR}" DEFINITION osui_swiftui_test_flags)
set(appintents_swiftui_source "${CMAKE_CURRENT_SOURCE_DIR}/src/View.swift")

add_darling_swift_library(_AppIntents_SwiftUI
	FRAMEWORK
	SOURCES
		${appintents_swiftui_source}
	MODULES
		AppIntents
		SwiftUI
		Foundation
	FLAGS
		${swiftui_flags}
		-disable-cross-import-overlays
	LINK_FLAGS
		"\"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\""
		"\"-Wl,-L,${CMAKE_BINARY_DIR}/src/frameworks/AppIntents\""
	LIBRARIES
		Foundation
)

# With -enable-cross-import-overlays, the compiler imports this module by itself where a source of this build imports
# both AppIntents and SwiftUI.
foreach (arch IN LISTS DARLING_ARCHS_64BIT)
	configure_file(SwiftUI.swiftoverlay
		"${DARLING_SWIFT_MODULE_DIR}/${arch}/AppIntents.swiftcrossimport/SwiftUI.swiftoverlay" COPYONLY)
endforeach ()

install(FILES Info.plist
	DESTINATION libexec/darling/System/Library/Frameworks/_AppIntents_SwiftUI.framework/Versions/A/Resources
)
InstallSymlink("Versions/Current/Resources"
	"${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/_AppIntents_SwiftUI.framework/Resources"
)

# A Mac Catalyst process finds the same binary there, and SwiftUI in /System/iOSSupport.
darling_iossupport_alias(_AppIntents_SwiftUI)

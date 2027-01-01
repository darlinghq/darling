project(_JetEngine_SwiftUI)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

if (TARGET swiftSwiftUI AND TARGET JetEngine)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")
	# What importing Darling's SwiftUI module takes; its directory keeps the flags.
	get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_RUNTIME_DIR}" DEFINITION osui_swiftui_test_flags)

	# An object first: JetEngine's module is in a directory of its own, which only this function searches.
	add_darling_swift_object(_JetEngine_SwiftUI
		SOURCES
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Modifiers.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Games.swift"
		MODULES SwiftUI Foundation
		SUBDIR_MODULES JetEngine/JetEngine
		MODULE_SUBDIR JetEngine
		FLAGS
			-enable-library-evolution
			${swiftui_flags}
			-Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/../JetEngine/swift/shims/module.modulemap")
	add_darling_swift_library(_JetEngine_SwiftUI
		PRIVATE_FRAMEWORK
		OBJECTS ${_JetEngine_SwiftUI_OBJECT}
		MODULES SwiftUI Foundation
		LINK_FLAGS
			"\"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\""
		LIBRARIES JetEngine
	)
	add_dependencies(swift_JetEngine_SwiftUI JetEngine)
	# Mac Catalyst binaries load it at its /System/iOSSupport path.
	darling_iossupport_alias(_JetEngine_SwiftUI PRIVATE)
endif()

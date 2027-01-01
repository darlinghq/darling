# The macOS ExtensionKit framework, which Mac applications link. The directory above is for iOSSupport/UIKit.
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_framework(ExtensionKit
	TARGET_NAME ExtensionKit_macOS
	CURRENT_VERSION
	VERSION A

	SOURCES
		src/EXHostViewController.m

	RESOURCES
		"Info.plist" "Info.plist"

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit
)
target_include_directories(ExtensionKit_macOS BEFORE PRIVATE include)
target_compile_options(ExtensionKit_macOS PRIVATE -fobjc-arc)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation AND TARGET swiftExtensionFoundation AND TARGET swiftAppKit AND TARGET swiftObjectiveC)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(ExtensionKit
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/swift/ExtensionKit.swift"
		MODULES Foundation ExtensionFoundation AppKit ObjectiveC
		FLAGS -import-underlying-module -enable-library-evolution
			-Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap)
	target_sources(ExtensionKit_macOS PRIVATE ${ExtensionKit_OBJECT})
	set_property(TARGET ExtensionKit_macOS APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(ExtensionKit_macOS PRIVATE "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		swiftFoundation swiftExtensionFoundation swiftAppKit swiftObjectiveC)
	add_dependencies(ExtensionKit_macOS swiftFoundation swiftExtensionFoundation swiftAppKit swiftObjectiveC)
endif()

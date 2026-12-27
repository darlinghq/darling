project(_AppIntents_UIKit)

# What AppIntents adds to UIKit, for Mac Catalyst applications; written in Swift, so not built without a toolchain.
if (NOT SWIFT_TOOLCHAIN_FOUND)
	message(STATUS "Skipping _AppIntents_UIKit.framework: no Swift toolchain")
	return()
endif()
if (NOT TARGET swiftAppIntents)
	return()
endif()
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)
set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")

add_darling_swift_object(_AppIntents_UIKit
	SOURCES
		src/Views.swift
		src/Scenes.swift
		src/Image.swift
	MODULES AppIntents Foundation CoreGraphics ObjectiveC Darwin
	MODULE_SUBDIR iOSSupport
	SUBDIR_MODULES iOSSupport/UIKit
	# No autolinking: it would add AppKit, which UIKit's headers mention.
	FLAGS -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
		-Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap
		-disable-cross-import-overlays -enable-library-evolution
		-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)

# With -enable-cross-import-overlays, the compiler imports this module by itself where a source of this build imports
# both AppIntents and UIKit. It has to be told of the directory for iOSSupport's modules.
foreach (arch IN LISTS DARLING_ARCHS_64BIT)
	configure_file(UIKit.swiftoverlay
		"${DARLING_SWIFT_MODULE_DIR}/${arch}/AppIntents.swiftcrossimport/UIKit.swiftoverlay" COPYONLY)
endforeach ()

add_framework(_AppIntents_UIKit
	IOSSUPPORT
	CURRENT_VERSION
	VERSION A
	SOURCES
		${_AppIntents_UIKit_OBJECT}
	RESOURCES
		Info.plist ${CMAKE_CURRENT_SOURCE_DIR}/Info.plist
	DEPENDENCIES
		UIKitCore
		system
		objc
		Foundation
)
set_target_properties(_AppIntents_UIKit PROPERTIES LINKER_LANGUAGE C)
set_property(TARGET _AppIntents_UIKit APPEND_STRING PROPERTY LINK_FLAGS
	" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
target_link_libraries(_AppIntents_UIKit PRIVATE "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
	"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib" swiftAppIntents swiftFoundation swiftObjectiveC)
add_dependencies(_AppIntents_UIKit swiftAppIntents swiftFoundation swiftObjectiveC)

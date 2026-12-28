# The same framework for Mac Catalyst, with UIKit's views in place of AppKit's. It is a second binary, because a Mac
# Catalyst process looks up every system path in /System/iOSSupport first. It has a directory of its own, because the
# files of a build are named after the module.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_darling_swift_object(_MapKit_SwiftUI
	SOURCES ${mapkit_swiftui_sources}
	MODULES MapKit CoreLocation SwiftUI Foundation
	MODULE_SUBDIR iOSSupport
	SUBDIR_MODULES iOSSupport/SwiftUIUIKit
	# No autolinking: it would add the macOS SwiftUI and AppKit.
	FLAGS ${swiftui_flags} -enable-library-evolution -disable-cross-import-overlays
		-DMAPKIT_UIKIT -Xcc -DMAPKIT_UIKIT=1
		-F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
		-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)

add_framework(_MapKit_SwiftUI
	IOSSUPPORT
	TARGET_NAME _MapKit_SwiftUI_iOSSupport
	CURRENT_VERSION
	VERSION A
	SOURCES
		${_MapKit_SwiftUI_OBJECT}
	DEPENDENCIES
		MapKit_iOSSupport
		CoreLocation
		UIKitCore
		system
		objc
		Foundation
		CoreFoundation
		CoreGraphics
)
set_target_properties(_MapKit_SwiftUI_iOSSupport PROPERTIES LINKER_LANGUAGE C)
set_property(TARGET _MapKit_SwiftUI_iOSSupport APPEND_STRING PROPERTY LINK_FLAGS
	" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
# swiftCoreTransferable has Never.body; what SwiftUI re-exports in the build tree is an empty stand-in for it.
set(modules swiftCoreTransferable swiftFoundation swiftObjectiveC swiftCoreGraphics swiftCoreFoundation swiftCoreLocation swiftDispatch swiftDarwin)
target_link_libraries(_MapKit_SwiftUI_iOSSupport PRIVATE "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
	"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib" swiftSwiftUI_iOSSupport ${modules})
add_dependencies(_MapKit_SwiftUI_iOSSupport swiftSwiftUI_iOSSupport swiftMapKit MapKit_iOSSupport ${modules})
# Where the linker finds that stand-in and SwiftUICore; only the macOS SwiftUI passes this on.
target_link_options(_MapKit_SwiftUI_iOSSupport PRIVATE "$<TARGET_PROPERTY:swiftSwiftUI,INTERFACE_LINK_OPTIONS>")

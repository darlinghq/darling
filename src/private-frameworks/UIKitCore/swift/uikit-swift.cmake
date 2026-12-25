# Copyright (C) 2026 Lubos Dolezel
#
# The Swift half of UIKit's API. As on macOS it is part of UIKitCore, under the Swift module name UIKit (binaries
# bind the symbols to UIKit, which re-exports UIKitCore); libswiftUIKit.dylib only re-exports UIKit.

set(DARLING_SWIFT_STDLIB_MODULES "${CMAKE_SOURCE_DIR}/src/external/swift/stdlib-modules")
set(DARLING_SWIFT_RUNTIME_DIR "${CMAKE_SOURCE_DIR}/src/external/swift")
set(uikit_overlays "${CMAKE_SOURCE_DIR}/src/external/swift/overlays")
set(uikit_sdk_ios_frameworks "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks")

file(GLOB UIKIT_SWIFT_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/swift/*.swift")
add_darling_swift_object(UIKit
	SOURCES ${UIKIT_SWIFT_SOURCES}
	MODULES Foundation CoreGraphics Dispatch CoreFoundation ObjectiveC Darwin Symbols DeveloperToolsSupport
	# iOSSupport's own directory: a macOS build that finds a UIKit module takes its UIKit code paths.
	MODULE_SUBDIR iOSSupport
	FLAGS -Xcc -fmodule-map-file=${uikit_overlays}/shims/overlay-shims.modulemap
		-F "${uikit_sdk_ios_frameworks}"
		-import-underlying-module -enable-library-evolution -module-link-name swiftUIKit
		-define-availability "SwiftStdlib 5.7:macOS 13.0")
target_sources(UIKitCore PRIVATE ${UIKit_OBJECT})

# The build directory first, as in add_darling_swift_library: the source directory's prebuilt overlays are x86_64 only.
set_property(TARGET UIKitCore APPEND_STRING PROPERTY LINK_FLAGS
	" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} -Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift -Wl,-L,${DARLING_SWIFT_RUNTIME_DIR}")
target_link_libraries(UIKitCore PRIVATE "${DARLING_SWIFT_RUNTIME_DIR}/libswiftCore.dylib"
	swiftFoundation swiftCoreGraphics swiftCoreFoundation swiftDispatch swiftObjectiveC swiftDarwin swiftSymbols swiftDeveloperToolsSupport)
foreach(module Foundation CoreGraphics CoreFoundation Dispatch ObjectiveC Darwin Symbols DeveloperToolsSupport)
	add_dependencies(UIKitCore swift${module})
endforeach()
# UIKit imports QuartzCore, whose CAMetalLayer.h imports Metal, so the objects autolink the Metal overlay when it is built.
if (TARGET swiftMetal)
	add_dependencies(UIKitCore swiftMetal)
endif()

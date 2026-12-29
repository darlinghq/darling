project(_PhotosUI_SwiftUI)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT
    OR NOT TARGET PhotosUI_macOS OR NOT TARGET swiftSwiftUI
    OR NOT TARGET swiftCoreTransferable OR NOT TARGET swiftUniformTypeIdentifiers
    OR NOT TARGET swiftAppKit OR NOT TARGET swiftFoundation
    OR NOT TARGET swiftDispatch OR NOT TARGET swiftObjectiveC OR NOT TARGET swiftDarwin)
	return()
endif()

set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_SWIFT_SOURCE_DIR}")
get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_SOURCE_DIR}" DEFINITION osui_swiftui_test_flags)

# Use add_darling_swift_object rather than add_darling_swift_library so MODULES PhotosUI
# depends on the macOS PhotosUI.swiftmodule without linking the iOSSupport swiftPhotosUI target.
add_darling_swift_object(_PhotosUI_SwiftUI
	SOURCES
		"${CMAKE_CURRENT_SOURCE_DIR}/src/_PhotosUI_SwiftUI.swift"
	MODULES
		PhotosUI
		SwiftUI
		CoreTransferable
		UniformTypeIdentifiers
		AppKit
		Foundation
		Dispatch
		ObjectiveC
		Darwin
	FLAGS
		${swiftui_flags}
		-module-link-name swift_PhotosUI_SwiftUI
		-enable-library-evolution
		-disable-cross-import-overlays
		-Xcc -fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap
)

set(DYLIB_INSTALL_NAME "/System/Library/Frameworks/_PhotosUI_SwiftUI.framework/Versions/A/_PhotosUI_SwiftUI")
set(DARLING_LIB_ARCHS ${DARLING_ARCHS_64BIT})
add_darling_library(swift_PhotosUI_SwiftUI SHARED ${_PhotosUI_SwiftUI_OBJECT})
set(framework_dir "${CMAKE_CURRENT_BINARY_DIR}/_PhotosUI_SwiftUI.framework/Versions/A")
set_target_properties(swift_PhotosUI_SwiftUI PROPERTIES
	LINKER_LANGUAGE C
	OUTPUT_NAME "_PhotosUI_SwiftUI"
	PREFIX ""
	SUFFIX ""
	LIBRARY_OUTPUT_DIRECTORY "${framework_dir}"
	RUNTIME_OUTPUT_DIRECTORY "${framework_dir}"
)
add_custom_command(TARGET swift_PhotosUI_SwiftUI POST_BUILD
	COMMAND "${CMAKE_COMMAND}" -E create_symlink "_PhotosUI_SwiftUI.framework/Versions/A/_PhotosUI_SwiftUI"
		"${CMAKE_CURRENT_BINARY_DIR}/libswift_PhotosUI_SwiftUI.dylib"
	VERBATIM)
set_property(TARGET swift_PhotosUI_SwiftUI APPEND_STRING PROPERTY LINK_FLAGS
	" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} -Wl,-L,\"${CMAKE_CURRENT_BINARY_DIR}\" -Wl,-L,\"${CMAKE_BINARY_DIR}/src/external/swift\" -Wl,-L,\"${DARLING_SWIFT_RUNTIME_DIR}\"")
add_dependencies(swift_PhotosUI_SwiftUI PhotosUI_macOS swiftSwiftUI swiftCoreTransferable swiftUniformTypeIdentifiers swiftAppKit swiftFoundation swiftDispatch swiftObjectiveC swiftDarwin)
target_link_libraries(swift_PhotosUI_SwiftUI
	system objc "${DARLING_SWIFT_RUNTIME_DIR}/libswiftCore.dylib"
	"${DARLING_SWIFT_RUNTIME_DIR}/libswift_Concurrency.dylib"
	PhotosUI_macOS swiftSwiftUI swiftCoreTransferable swiftUniformTypeIdentifiers
	swiftAppKit swiftFoundation swiftDispatch swiftObjectiveC swiftDarwin
	AppKit Foundation
)
if (TARGET swiftPhotos)
	add_dependencies(swift_PhotosUI_SwiftUI swiftPhotos)
	target_link_libraries(swift_PhotosUI_SwiftUI swiftPhotos)
endif()

foreach (arch IN LISTS DARLING_ARCHS_64BIT)
	configure_file(SwiftUI.swiftoverlay
		"${DARLING_SWIFT_MODULE_DIR}/${arch}/PhotosUI.swiftcrossimport/SwiftUI.swiftoverlay" COPYONLY)
endforeach()

install(TARGETS swift_PhotosUI_SwiftUI
	DESTINATION libexec/darling/System/Library/Frameworks/_PhotosUI_SwiftUI.framework/Versions/A)
InstallSymlink("A"
	"${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/_PhotosUI_SwiftUI.framework/Versions/Current")
InstallSymlink("Versions/Current/_PhotosUI_SwiftUI"
	"${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/_PhotosUI_SwiftUI.framework/_PhotosUI_SwiftUI")
install(FILES Info.plist
	DESTINATION libexec/darling/System/Library/Frameworks/_PhotosUI_SwiftUI.framework/Versions/A/Resources)
InstallSymlink("Versions/Current/Resources"
	"${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/_PhotosUI_SwiftUI.framework/Resources")

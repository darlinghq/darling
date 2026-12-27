project(PhotosUI)

# Both frameworks have the same name and share one link in framework-include. The iOSSupport one, generated last, has
# it; the macOS one names its headers itself.
remove_sdk_framework(PhotosUI)
generate_sdk_framework(PhotosUI
    VERSION A
    HEADER "macos/include/PhotosUI"
)

remove_sdk_framework(PhotosUI IOSSUPPORT)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(PhotosUI IOSSUPPORT
    VERSION A
    HEADER "include/PhotosUI"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(PhotosUI
    IOSSUPPORT
    CURRENT_VERSION
    VERSION A

    SOURCES
        src/PhotosUI.m

    DEPENDENCIES
        UIKitCore
        system
        objc
        Foundation
)
target_include_directories(PhotosUI PRIVATE
    ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include)
target_compile_options(PhotosUI PRIVATE -fobjc-arc)

# The library Swift code links for `import PhotosUI`.
set(DYLIB_INSTALL_NAME "/System/iOSSupport/usr/lib/swift/libswiftPhotosUI.dylib")
add_darling_library(swiftPhotosUI SHARED swift/libswiftPhotosUI.S)
target_link_libraries(swiftPhotosUI system)
set_target_properties(swiftPhotosUI PROPERTIES LINKER_LANGUAGE C OUTPUT_NAME "swiftPhotosUI")
reexport(swiftPhotosUI PhotosUI ${CMAKE_CURRENT_BINARY_DIR}/PhotosUI)
install(TARGETS swiftPhotosUI DESTINATION libexec/darling/System/iOSSupport/usr/lib/swift)

# The Swift API of PhotosUI is part of the framework, as on macOS; libswiftPhotosUI re-exports it.
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
    set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
    # PhotosUI's headers import Photos, so when its overlay is built the object autolinks libswiftPhotos: compiled
    # after it, so that it always does, and linked after it.
    set(photosui_swift_modules Foundation)
    if (TARGET swiftPhotos)
        list(APPEND photosui_swift_modules Photos)
    endif()
    add_darling_swift_object(PhotosUI
        SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/swift/PhotosUI.swift"
        MODULES ${photosui_swift_modules}
        MODULE_SUBDIR iOSSupport
        FLAGS -F "${DARLING_SWIFT_SDK}/System/iOSSupport/System/Library/Frameworks"
            -import-underlying-module -enable-library-evolution -module-link-name swiftPhotosUI)
    target_sources(PhotosUI PRIVATE ${PhotosUI_OBJECT})
    set_property(TARGET PhotosUI APPEND_STRING PROPERTY LINK_FLAGS
        " -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
    target_link_libraries(PhotosUI PRIVATE "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" swiftFoundation)
    add_dependencies(PhotosUI swiftFoundation)
    if (TARGET swiftPhotos)
        target_link_libraries(PhotosUI PRIVATE swiftPhotos)
    endif()
endif()

# The macOS framework of the same name, which Mac applications link. It is not the UIKit one above.
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(photosui_macos_sources
    macos/src/PHPicker.m
    macos/src/PHPickerItem.m
    macos/src/PHPickerViewController.m
    macos/src/PHProjectElement.m
    macos/src/PHProjectInfo.m
    macos/src/PHProjectMapElementAnnotation.m
    macos/src/PHProjectTypeDescription.m
    macos/src/PhotosExtensionHost.m
)
add_framework(PhotosUI
    TARGET_NAME PhotosUI_macOS
    CURRENT_VERSION
    VERSION A

    SOURCES
        src/PhotosUI_macOS.m
        ${photosui_macos_sources}

    DEPENDENCIES
        system
        objc
        Foundation
        AppKit
        CoreServices
        MapKit
        Photos
)
target_include_directories(PhotosUI_macOS BEFORE PRIVATE macos/include)
set_source_files_properties(${photosui_macos_sources} PROPERTIES COMPILE_OPTIONS "-fobjc-arc;-Wno-unguarded-availability-new")
# Its own output directory: both binaries are called PhotosUI.
set_target_properties(PhotosUI_macOS PROPERTIES LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/macos")
set(photosui_macos_dir "${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/PhotosUI.framework")
InstallSymlink("A" "${photosui_macos_dir}/Versions/Current")
InstallSymlink("Versions/Current/PhotosUI" "${photosui_macos_dir}/PhotosUI")

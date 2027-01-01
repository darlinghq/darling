# The macOS framework, which Mac applications link. The one in the directory above is for UIKit.
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(photosui_macos_sources
    src/PHPicker.m
    src/PHPickerItem.m
    src/PHPickerViewController.m
    src/PHProjectElement.m
    src/PHProjectInfo.m
    src/PHProjectMapElementAnnotation.m
    src/PHProjectTypeDescription.m
    src/PhotosExtensionHost.m
)
add_framework(PhotosUI
    TARGET_NAME PhotosUI_macOS
    CURRENT_VERSION
    VERSION A

    SOURCES
        ../src/PhotosUI_macOS.m
        ${photosui_macos_sources}

    DEPENDENCIES
        system
        objc
        Foundation
        AppKit
        CoreGraphics
        CoreServices
        MapKit
        Photos
)
target_include_directories(PhotosUI_macOS BEFORE PRIVATE include)
set_source_files_properties(${photosui_macos_sources} PROPERTIES COMPILE_OPTIONS "-fobjc-arc;-Wno-unguarded-availability-new")
set(photosui_macos_dir "${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/PhotosUI.framework")
InstallSymlink("A" "${photosui_macos_dir}/Versions/Current")
InstallSymlink("Versions/Current/PhotosUI" "${photosui_macos_dir}/PhotosUI")

# The Swift API of the photo picker is part of the framework, as on macOS.
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
    set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
    set(photosui_swift_modules Foundation CoreGraphics ObjectiveC)
    if (TARGET swiftPhotos)
        list(APPEND photosui_swift_modules Photos)
    endif()
    add_darling_swift_object(PhotosUI
        SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/../swift/PhotosUI.swift" "${CMAKE_CURRENT_SOURCE_DIR}/swift/PHPickerUpdate.swift"
        MODULES ${photosui_swift_modules}
        FLAGS -import-underlying-module -enable-library-evolution)
    target_sources(PhotosUI_macOS PRIVATE ${PhotosUI_OBJECT})
    set_property(TARGET PhotosUI_macOS APPEND_STRING PROPERTY LINK_FLAGS
        " -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
    target_link_libraries(PhotosUI_macOS PRIVATE "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" swiftFoundation swiftCoreGraphics swiftObjectiveC)
    add_dependencies(PhotosUI_macOS swiftFoundation swiftCoreGraphics swiftObjectiveC)
    if (TARGET swiftPhotos)
        target_link_libraries(PhotosUI_macOS PRIVATE swiftPhotos)
    endif()
endif()

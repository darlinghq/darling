project(ShareSheet)

# Activities and document interaction; macOS has them here, re-exported by UIKit.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(ShareSheet
    IOSSUPPORT
    PRIVATE
    CURRENT_VERSION
    VERSION A
    SOURCES
        src/UIActivity.m
        src/UIActivityViewController.m
        src/UIDocumentInteractionController.m
        src/UIActivityCollaborationModeRestriction.m
        src/UIActivityItemCustomization.m
    DEPENDENCIES
        UIKitCore
        UIKitMacHelper
        PrintKitUI
        CoreGraphics
        UniformTypeIdentifiers
        Foundation
        CoreFoundation
        objc
        system
)
target_include_directories(ShareSheet PRIVATE
    ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include
    ${CMAKE_SOURCE_DIR}/src/private-frameworks/UIKitMacHelper/include
    ${CMAKE_SOURCE_DIR}/src/private-frameworks/UIKitCore/src
    src)
target_compile_options(ShareSheet PRIVATE -fobjc-arc)

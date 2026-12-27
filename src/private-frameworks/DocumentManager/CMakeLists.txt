project(DocumentManager)

# The document browser; macOS has it here, re-exported by UIKit.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(DocumentManager
    IOSSUPPORT
    PRIVATE
    CURRENT_VERSION
    VERSION A
    SOURCES
        src/UIDocumentBrowserViewController.m
        src/UIDocumentBrowserActions.m
    DEPENDENCIES
        UIKitCore
        UIKitMacHelper
        CoreGraphics
        UniformTypeIdentifiers
        Foundation
        CoreFoundation
        objc
        system
)
target_include_directories(DocumentManager PRIVATE
    ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include
    ${CMAKE_SOURCE_DIR}/src/private-frameworks/UIKitMacHelper/include
    ${CMAKE_SOURCE_DIR}/src/private-frameworks/UIKitCore/src
    src)
target_compile_options(DocumentManager PRIVATE -fobjc-arc)

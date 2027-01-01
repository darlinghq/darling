project(PrintKitUI)

# The Catalyst print interface; macOS has it here, re-exported by UIKit.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(PrintKitUI
    IOSSUPPORT
    PRIVATE
    CURRENT_VERSION
    VERSION A
    SOURCES
        src/UIPrintFormatting.m
        src/UIPrintInteractionController.m
    DEPENDENCIES
        UIKitCore
        UIKitMacHelper
        QuartzCore
        CoreText
        CoreGraphics
        UniformTypeIdentifiers
        Foundation
        CoreFoundation
        objc
        system
)
target_include_directories(PrintKitUI PRIVATE
    ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include
    ${CMAKE_SOURCE_DIR}/src/private-frameworks/UIKitMacHelper/include
    ${CMAKE_SOURCE_DIR}/src/private-frameworks/UIKitCore/src
    src)
target_compile_options(PrintKitUI PRIVATE -fobjc-arc)

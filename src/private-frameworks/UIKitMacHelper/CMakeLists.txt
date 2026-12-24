project(UIKitMacHelper)

# The AppKit side of a Mac Catalyst process: UIKitCore reaches the native
# application, windows, input, displays and pasteboard only through this
# framework, and this is the only UIKit layer that links AppKit.

set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(UIKitMacHelper
    PRIVATE
    CURRENT_VERSION
    VERSION A
    SOURCES
        src/UIMHApplication.m
        src/UIMHHostWindow.m
        src/UIMHDisplay.m
        src/UIMHPasteboard.m
        src/UIMHGraphicsContext.m
        src/UIMHAppearance.m
        src/UIMHMenu.m
        src/UIMHAccessibility.m
        src/UIMHSystem.m
        src/UIMHPanels.m
        src/UIMHPrinting.m
        src/UIMHTextServices.m
    DEPENDENCIES
        AppKit
        QuartzCore
        Foundation
        CoreFoundation
        CoreGraphics
        CoreServices
        objc
        system
)
target_include_directories(UIKitMacHelper PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_options(UIKitMacHelper PRIVATE -fobjc-arc)

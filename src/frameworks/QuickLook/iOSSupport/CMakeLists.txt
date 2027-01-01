project(QuickLook_iOSSupport)

# The Mac Catalyst QuickLook, with the classes that exist there on UIKit.
darling_iossupport_twin(QuickLook
    SOURCES
        QLPreviewController.m
    DEPENDENCIES
        system
        objc
        Foundation
        CoreFoundation
        CoreGraphics
        ImageIO
        UniformTypeIdentifiers
)

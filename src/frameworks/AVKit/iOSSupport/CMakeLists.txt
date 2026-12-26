project(AVKit_iOSSupport)

# The Mac Catalyst AVKit, with the classes that exist there on UIKit.
darling_iossupport_twin(AVKit
    SOURCES
        AVKitUIKit.m
    DEPENDENCIES
        system
        objc
        Foundation
        AppKit
)

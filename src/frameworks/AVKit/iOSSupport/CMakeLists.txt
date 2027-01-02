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
        AVFoundation
        AVFAudio # re-exported by AVFoundation
        QuartzCore
)

# Keeps the macOS AVRoutePickerView out of the twin, which has its own.
target_compile_definitions(AVKit_iOSSupport PRIVATE DARLING_IOSSUPPORT=1)

project(CoreAudioKit_iOSSupport)

# The iOS / Mac Catalyst CoreAudioKit, adding Bluetooth MIDI and Inter-App Audio UIKit classes.
darling_iossupport_twin(CoreAudioKit
    SOURCES
        CoreAudioKitIOS.m
    DEPENDENCIES
        system
        objc
        Foundation
        AppKit
)

project(MediaPlayer_iOSSupport)

# The Mac Catalyst MediaPlayer, with the classes that exist there on UIKit.
darling_iossupport_twin(MediaPlayer
    SOURCES
        MPVolumeView.m
        MPPodcastsClasses.m
    DEPENDENCIES
        system
        objc
        Foundation
        AppKit
)

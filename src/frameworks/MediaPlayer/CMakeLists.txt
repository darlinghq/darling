project(MediaPlayer)

remove_sdk_framework(MediaPlayer)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(MediaPlayer
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/MediaPlayer"
)

add_framework(MediaPlayer
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/MediaPlayer.m
        src/MPStringConstants.m
        src/MPMediaLibrary.m
        src/MPMediaQuery.m
        src/MPMusicPlayerController.m

    DEPENDENCIES
        system
        objc
        Foundation
        AppKit
)
target_include_directories(MediaPlayer PRIVATE include ${CMAKE_SOURCE_DIR}/src/mediaremoted)

# The Mac Catalyst framework of the same name: the classes that exist only on UIKit, over this framework.
add_subdirectory(iOSSupport)

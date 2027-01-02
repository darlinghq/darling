project(iTunesLibrary)

remove_sdk_framework(iTunesLibrary)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(iTunesLibrary
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/iTunesLibrary"
)

add_framework(iTunesLibrary
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/ITLibrary.m
        src/ITLibMediaEntity.m
        src/ITLibMediaItem.m
        src/ITLibConstants.m

    DEPENDENCIES
        system
        objc
        Foundation
)

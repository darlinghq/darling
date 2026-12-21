project(CoreEmoji)

remove_sdk_framework(CoreEmoji
    PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "167.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CoreEmoji
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/CoreEmoji"
    PRIVATE
)

add_framework(CoreEmoji
    FAT
    CURRENT_VERSION
    PRIVATE
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/CEMCore.c
        src/CoreEmoji.c
        src/CEMUnimplemented.c

    DEPENDENCIES
        system
        CoreFoundation
)

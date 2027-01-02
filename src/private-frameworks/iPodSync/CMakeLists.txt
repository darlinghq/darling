project(iPodSync)

remove_sdk_framework(iPodSync
    PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "121.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(iPodSync
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/iPodSync"
    PRIVATE
)

add_framework(iPodSync
    FAT
    CURRENT_VERSION
    PRIVATE
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/iPodSync.c

    DEPENDENCIES
        system
)

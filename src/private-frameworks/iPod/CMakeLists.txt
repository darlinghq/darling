project(iPod)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

remove_sdk_framework(iPod
    PRIVATE
)

generate_sdk_framework(iPod
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/iPod"
    PRIVATE
)

add_framework(iPod
    FAT
    CURRENT_VERSION
    PRIVATE
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/iPod.c

    DEPENDENCIES
        system
)

project(iPodSync)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "121.0.0")
set(FRAMEWORK_VERSION "A")

remove_sdk_framework(iPodSync
    PRIVATE
)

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
        src/iPodSync.m
        src/iPodContactFilter.m
        src/iPodCalendarFilter.m

    DEPENDENCIES
        system
        objc
        Foundation
)

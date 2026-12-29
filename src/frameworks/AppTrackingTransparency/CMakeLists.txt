project(AppTrackingTransparency)

remove_sdk_framework(AppTrackingTransparency)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(AppTrackingTransparency
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/AppTrackingTransparency"
)

add_framework(AppTrackingTransparency
    IOSSUPPORT_ALIAS
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/AppTrackingTransparency.m

    DEPENDENCIES
        system
        objc
        Foundation
)

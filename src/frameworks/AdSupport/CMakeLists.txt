project(AdSupport)

remove_sdk_framework(AdSupport)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(AdSupport
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/AdSupport"
)

add_framework(AdSupport
    IOSSUPPORT_ALIAS
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/AdSupport.m

    DEPENDENCIES
        system
        objc
        Foundation
)

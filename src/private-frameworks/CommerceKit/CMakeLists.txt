project(CommerceKit)

remove_sdk_framework(CommerceKit
    PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "379.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CommerceKit
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/CommerceKit"
    PRIVATE
)

# CommerceKit has no 32-bit image on the oldest checked macOS release.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(CommerceKit
    CURRENT_VERSION
    PRIVATE
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/Classes.m
        src/CommerceKit.c

    DEPENDENCIES
        system
        objc
        CoreFoundation
        Foundation
)

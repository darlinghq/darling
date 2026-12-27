project(NetworkExtension)

remove_sdk_framework(NetworkExtension)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(NetworkExtension
    VERSION A
    HEADER "include/NetworkExtension"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(NetworkExtension
    CURRENT_VERSION
    VERSION A

    SOURCES
        src/NetworkExtension.m

    DEPENDENCIES
        system
        objc
        Foundation
)
target_compile_options(NetworkExtension PRIVATE -fobjc-arc)

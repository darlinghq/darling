project(PushKit)

remove_sdk_framework(PushKit)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(PushKit
    VERSION A
    HEADER "include/PushKit"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(PushKit
    CURRENT_VERSION
    VERSION A

    SOURCES
        src/PushKit.m

    DEPENDENCIES
        system
        objc
        Foundation
)
target_compile_options(PushKit PRIVATE -fobjc-arc)

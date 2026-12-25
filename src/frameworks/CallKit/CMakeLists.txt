project(CallKit)

remove_sdk_framework(CallKit)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(CallKit
    VERSION A
    HEADER "include/CallKit"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(CallKit
    CURRENT_VERSION
    VERSION A

    SOURCES
        src/CallKit.m

    DEPENDENCIES
        system
        objc
        Foundation
)
target_compile_options(CallKit PRIVATE -fobjc-arc)

project(ClassKit)

remove_sdk_framework(ClassKit)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(ClassKit
    VERSION A
    HEADER "include/ClassKit"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(ClassKit
    CURRENT_VERSION
    VERSION A

    SOURCES
        src/CLSQuery.m

    DEPENDENCIES
        system
        objc
        Foundation
        CoreGraphics
)
target_compile_options(ClassKit PRIVATE -fvisibility=hidden)

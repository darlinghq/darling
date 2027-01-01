project(Intents)

remove_sdk_framework(Intents)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(Intents
    VERSION A
    HEADER "include/Intents"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(Intents
    CURRENT_VERSION
    VERSION A

    SOURCES
        src/Intents.m

    DEPENDENCIES
        system
        objc
        Foundation
        CoreLocation
)
target_compile_options(Intents PRIVATE -fobjc-arc)

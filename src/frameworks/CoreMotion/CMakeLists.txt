project(CoreMotion)

remove_sdk_framework(CoreMotion)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(CoreMotion
    VERSION A
    HEADER "include/CoreMotion"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(CoreMotion
    CURRENT_VERSION
    VERSION A

    SOURCES
        src/CoreMotion.m

    DEPENDENCIES
        system
        objc
        Foundation
        CoreLocation
)
target_compile_options(CoreMotion PRIVATE -fobjc-arc)

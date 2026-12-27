project(AdServices)

remove_sdk_framework(AdServices)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(AdServices
    VERSION A
    HEADER "include/AdServices"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(AdServices
    CURRENT_VERSION
    VERSION A

    SOURCES
        src/AdServices.m

    DEPENDENCIES
        system
        objc
        Foundation
)
target_compile_options(AdServices PRIVATE -fobjc-arc)

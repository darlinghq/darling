project(WatchConnectivity)

remove_sdk_framework(WatchConnectivity IOSSUPPORT)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(WatchConnectivity IOSSUPPORT
    VERSION A
    HEADER "include/WatchConnectivity"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(WatchConnectivity
    IOSSUPPORT
    CURRENT_VERSION
    VERSION A

    SOURCES
        src/WatchConnectivity.m

    DEPENDENCIES
        system
        objc
        Foundation
)
target_compile_options(WatchConnectivity PRIVATE -fobjc-arc)

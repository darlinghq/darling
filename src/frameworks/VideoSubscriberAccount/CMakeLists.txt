project(VideoSubscriberAccount)

remove_sdk_framework(VideoSubscriberAccount)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(VideoSubscriberAccount
    VERSION A
    HEADER "include/VideoSubscriberAccount"
    MODULE_MAP "module.modulemap"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(VideoSubscriberAccount
    CURRENT_VERSION
    IOSSUPPORT_ALIAS
    VERSION A

    SOURCES
        src/VideoSubscriberAccount.m

    RESOURCES
        "Info.plist" "Info.plist"

    DEPENDENCIES
        system
        objc
        Foundation
)
target_include_directories(VideoSubscriberAccount BEFORE PRIVATE include)
target_compile_options(VideoSubscriberAccount PRIVATE -fobjc-arc)

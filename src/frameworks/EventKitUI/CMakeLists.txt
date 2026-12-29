project(EventKitUI)

remove_sdk_framework(EventKitUI IOSSUPPORT)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(EventKitUI IOSSUPPORT
    VERSION A
    HEADER "include/EventKitUI"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(EventKitUI
    IOSSUPPORT
    CURRENT_VERSION
    VERSION A

    SOURCES
        src/EventKitUI.m

    DEPENDENCIES
        UIKitCore
        system
        objc
        Foundation
)
target_include_directories(EventKitUI PRIVATE
    ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include)
target_compile_options(EventKitUI PRIVATE -fobjc-arc)

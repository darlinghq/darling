project(PassKit)

remove_sdk_framework(PassKit IOSSUPPORT)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(PassKit IOSSUPPORT
    VERSION A
    HEADER "include/PassKit"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(PassKit
    IOSSUPPORT
    CURRENT_VERSION
    VERSION A

    SOURCES
        src/PassKit.m

    DEPENDENCIES
        UIKitCore
        system
        objc
        Foundation
)
target_include_directories(PassKit PRIVATE
    ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include)
target_compile_options(PassKit PRIVATE -fobjc-arc)

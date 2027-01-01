project(ReplayKit)

remove_sdk_framework(ReplayKit IOSSUPPORT)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(ReplayKit IOSSUPPORT
    VERSION A
    HEADER "include/ReplayKit"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(ReplayKit
    IOSSUPPORT
    CURRENT_VERSION
    VERSION A

    SOURCES
        src/ReplayKit.m

    DEPENDENCIES
        UIKitCore
        system
        objc
        Foundation
)
target_include_directories(ReplayKit PRIVATE
    ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include)
target_compile_options(ReplayKit PRIVATE -fobjc-arc)
# Catalyst programs linked against ReplayKit bind SCStreamErrorDomain to it: it re-exports ScreenCaptureKit.
reexport(ReplayKit ScreenCaptureKit ${CMAKE_BINARY_DIR}/src/frameworks/ScreenCaptureKit/ScreenCaptureKit)

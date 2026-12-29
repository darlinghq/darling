project(MessageUI)

remove_sdk_framework(MessageUI IOSSUPPORT)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(MessageUI IOSSUPPORT
    VERSION A
    HEADER "include/MessageUI"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(MessageUI
    IOSSUPPORT
    CURRENT_VERSION
    VERSION A

    SOURCES
        src/MessageUI.m
        src/MFComposeRecipients.m

    DEPENDENCIES
        UIKitCore
        system
        objc
        Foundation
)
target_include_directories(MessageUI PRIVATE
    ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include)
target_compile_options(MessageUI PRIVATE -fobjc-arc)

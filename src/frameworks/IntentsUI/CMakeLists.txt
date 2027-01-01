project(IntentsUI)

remove_sdk_framework(IntentsUI IOSSUPPORT)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(IntentsUI IOSSUPPORT
    VERSION A
    HEADER "include/IntentsUI"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(IntentsUI
    IOSSUPPORT
    CURRENT_VERSION
    VERSION A

    SOURCES
        src/IntentsUI.c
        src/INUIRemoteViewController.m

    DEPENDENCIES
        UIKitCore
        system
        objc
        Foundation
)
target_include_directories(IntentsUI PRIVATE
    ${CMAKE_SOURCE_DIR}/src/frameworks/UIKit/include)
set_source_files_properties(src/INUIRemoteViewController.m PROPERTIES COMPILE_OPTIONS "-fobjc-arc")

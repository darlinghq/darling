project(BackgroundTasks)

remove_sdk_framework(BackgroundTasks)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(BackgroundTasks
    VERSION A
    HEADER "include/BackgroundTasks"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(BackgroundTasks
    CURRENT_VERSION
    VERSION A

    SOURCES
        src/BackgroundTasks.m

    DEPENDENCIES
        system
        objc
        Foundation
)
target_compile_options(BackgroundTasks PRIVATE -fobjc-arc)

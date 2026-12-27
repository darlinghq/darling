project(Social)

remove_sdk_framework(Social IOSSUPPORT)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(Social IOSSUPPORT
    VERSION A
    HEADER "include/Social"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(Social
    IOSSUPPORT
    CURRENT_VERSION
    VERSION A

    SOURCES
        src/Social.c

    DEPENDENCIES
        system
)

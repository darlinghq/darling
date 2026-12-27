project(MobileCoreServices)

remove_sdk_framework(MobileCoreServices IOSSUPPORT)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(MobileCoreServices IOSSUPPORT
    VERSION A
    HEADER "include/MobileCoreServices"
)

# The framework exists only for 64-bit processes, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(MobileCoreServices
    IOSSUPPORT
    CURRENT_VERSION
    VERSION A

    SOURCES
        src/MobileCoreServices.c

    DEPENDENCIES
        system
)
reexport(MobileCoreServices CoreServices ${CMAKE_BINARY_DIR}/src/frameworks/CoreServices/CoreServices)

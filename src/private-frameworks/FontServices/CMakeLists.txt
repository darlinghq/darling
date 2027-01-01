project(FontServices)

remove_sdk_framework(FontServices
    PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(FontServices
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/FontServices"
    PRIVATE
)

add_framework(FontServices
    FAT
    CURRENT_VERSION
    PRIVATE
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/FontServices.c

    DEPENDENCIES
        system
)

set(DYLIB_INSTALL_NAME "/System/Library/PrivateFrameworks/FontServices.framework/libFontParser.dylib")
add_darling_library(FontParser SHARED
    src/FontParser.c
)
make_fat(FontParser)
target_link_libraries(FontParser system CoreFoundation CoreGraphics)
set_property(TARGET FontParser PROPERTY DYLIB_INSTALL_NAME ${DYLIB_INSTALL_NAME})
install(TARGETS FontParser DESTINATION libexec/darling/System/Library/PrivateFrameworks/FontServices.framework)

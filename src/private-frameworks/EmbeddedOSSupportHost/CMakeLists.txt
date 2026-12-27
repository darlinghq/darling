# SPDX-License-Identifier: GPL-3.0-only

project(EmbeddedOSSupportHost)

remove_sdk_framework(EmbeddedOSSupportHost
    PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(EmbeddedOSSupportHost
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/EmbeddedOSSupportHost"
    PRIVATE
)

add_framework(EmbeddedOSSupportHost
    FAT
    CURRENT_VERSION
    PRIVATE
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/EmbeddedOSSupportHost.c

    DEPENDENCIES
        system
)

target_compile_options(EmbeddedOSSupportHost PRIVATE -fvisibility=hidden)

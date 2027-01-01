# SPDX-License-Identifier: GPL-3.0-only
project(EAP8021X)

remove_sdk_framework(EAP8021X
    PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(EAP8021X
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/EAP8021X"
    PRIVATE
)

add_framework(EAP8021X
    FAT
    CURRENT_VERSION
    PRIVATE
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/EAP8021X.c

    DEPENDENCIES
        system
)

target_include_directories(EAP8021X PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_options(EAP8021X PRIVATE -fvisibility=hidden)

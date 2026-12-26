# SPDX-License-Identifier: GPL-3.0-only

project(CaptiveNetwork)

remove_sdk_framework(CaptiveNetwork
    PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CaptiveNetwork
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/CaptiveNetwork"
    PRIVATE
)

add_framework(CaptiveNetwork
    FAT
    CURRENT_VERSION
    PRIVATE
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/CaptiveNetwork.c

    DEPENDENCIES
        system
)

target_compile_options(CaptiveNetwork PRIVATE -fvisibility=hidden)

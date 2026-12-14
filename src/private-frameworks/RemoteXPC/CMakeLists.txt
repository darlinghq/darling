project(RemoteXPC)

remove_sdk_framework(RemoteXPC PRIVATE)
set(FRAMEWORK_VERSION "A")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(RemoteXPC
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/RemoteXPC"
    PRIVATE
)

add_framework(RemoteXPC
    FAT
    CURRENT_VERSION
    PRIVATE
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/connection.m
        src/stream.c
        src/wire.c

    DEPENDENCIES
        Foundation
        RemoteServiceDiscovery
        objc
        system
        xpc
)
target_include_directories(RemoteXPC PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_options(RemoteXPC PRIVATE -fblocks)

project(RemoteServiceDiscovery)

remove_sdk_framework(RemoteServiceDiscovery
    PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(RemoteServiceDiscovery
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/RemoteServiceDiscovery"
    PRIVATE
)

add_framework(RemoteServiceDiscovery
    FAT
    CURRENT_VERSION
    PRIVATE
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/RemoteServiceDiscovery.m

    DEPENDENCIES
        Foundation
        objc
        xpc
        system
)
target_include_directories(RemoteServiceDiscovery PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_options(RemoteServiceDiscovery PRIVATE -fblocks)

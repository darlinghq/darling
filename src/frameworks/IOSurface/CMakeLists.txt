project(IOSurface)

remove_sdk_framework(IOSurface)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(IOSurface
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/IOSurface"
    MODULE_MAP "module.modulemap"
)

# dmabuf.c calls into the host C library through the ELF loader.
include_directories(${CMAKE_SOURCE_DIR}/src/startup/mldr/elfcalls)
# The IOSurface service's calls (IOSurfaceObjC.m) take darlingserver's types.
include_directories(${CMAKE_SOURCE_DIR}/src/external/darlingserver/include)

add_framework(IOSurface
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/IOSurfaceDebugDescription.m
        src/IOSurfaceRemoteServer.m
        src/components.m
        src/api.m
        src/constants.m
        src/IOSurfaceObjC.m
        src/IOSurfacePrivate.m
        src/dmabuf.c
        src/diag.m
        src/gpubuffer.c

    DEPENDENCIES
        system
        objc
        Foundation
        IOKit
)

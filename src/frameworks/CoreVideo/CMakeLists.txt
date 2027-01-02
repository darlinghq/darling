project(CoreVideo)

remove_sdk_framework(CoreVideo)

set(DYLIB_COMPAT_VERSION "1.2.0")
set(DYLIB_CURRENT_VERSION "1.5.0")

set(FRAMEWORK_VERSION "A")

include_directories(BEFORE ${CMAKE_CURRENT_BINARY_DIR})
# CVOpenGLESTexture.h uses the GL types of OpenGLES.framework's headers.
include_directories(${CMAKE_SOURCE_DIR}/src/frameworks/OpenGLES/include)

generate_sdk_framework(CoreVideo
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/CoreVideo"
)

set(corevideo_sources
    src/constants.c
    src/CVPixelBuffer.c
    src/CVPrivateFailLoud.c
    src/CVPixelFormatDescription.c
    src/CVMetalTexture.m
    src/CVOpenGLTextureCache.c
    src/CVOpenGLESTextureCache.c
    src/CVHostTime.c
    src/CVDisplayLink.mm
)

add_framework(CoreVideo
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
	    ${corevideo_sources}

    DEPENDENCIES
        system
        Foundation
        CoreGraphics
        IOSurface
        Metal
        OpenGL
        cxx
)

if (DARLING_PPC)
    darling_ppc_framework(CoreVideo
        SOURCES ${corevideo_sources}
        LIBRARIES Foundation CoreGraphics OpenGL cxx)
endif ()

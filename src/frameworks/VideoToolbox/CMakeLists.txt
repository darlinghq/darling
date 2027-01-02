project(VideoToolbox)

remove_sdk_framework(VideoToolbox)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(VideoToolbox
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/VideoToolbox"
)

option(DARLING_VDEC_DARLINGHOST "Use libdarlinghost video decode backend" OFF)

if (DARLING_VDEC_DARLINGHOST)
    find_package(FFmpeg)
    include_directories(
        ${CMAKE_SOURCE_DIR}/src/desktop-integration/darlinghost/include
        ${CMAKE_SOURCE_DIR}/src/CoreAudio
    )
    add_compile_definitions(DARLING_VDEC_DARLINGHOST)
    set(VT_EXTRA_SOURCES src/vt_backend_darlinghost.c)
    set(VT_EXTRA_DEPS darlinghost) # provided by src/desktop-integration/darlinghost (PR #7490)
    if (FFMPEG_FOUND)
        include_directories(${FFMPEG_INCLUDE_DIR})
        add_compile_definitions(DARLING_VT_HAS_COMPRESSION)
        list(APPEND VT_EXTRA_SOURCES src/VTCompressionSession.c)
        list(APPEND VT_EXTRA_DEPS avcodec avutil swscale)
    endif()
else()
    find_package(FFmpeg REQUIRED)
    include_directories(
        ${FFMPEG_INCLUDE_DIR}
        ${CMAKE_SOURCE_DIR}/src/CoreAudio
    )
    set(VT_EXTRA_SOURCES src/VTCompressionSession.c)
    set(VT_EXTRA_DEPS avcodec avutil swscale)
endif()

add_framework(VideoToolbox
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/VideoToolbox.m
        src/VTLowLatencySuperResolutionScaler.m
        src/VTCompressionProperties.c
        src/VTDecompressionProperties.c
        src/VTPixelRotationSession.c
        src/VTPixelTransferProperties.c
        src/FigMetalTransferHelper.m
        src/VTFrameProcessor.m
        src/VTSessions.c
        src/VTUtilities.c
        ${VT_EXTRA_SOURCES}

    DEPENDENCIES
        system
        objc
        Foundation
        CoreMedia
        CoreVideo
        CoreGraphics
        ${VT_EXTRA_DEPS}
)


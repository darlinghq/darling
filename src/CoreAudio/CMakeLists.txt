project(CoreAudio_root)
include(wrap_elf)

remove_sdk_framework(AudioToolbox)
remove_sdk_framework(AudioUnit)
remove_sdk_framework(CoreAudio)

# The libdarlinghost backend replaces PulseAudio (see CoreAudio/CMakeLists.txt, which declares the same option for builds of that directory alone).
option(HAVE_DARLINGHOST_AUDIO "Build CoreAudio over libdarlinghost instead of PulseAudio" OFF)

add_definitions(-DENABLE_PULSEAUDIO)

find_package(FFmpeg REQUIRED)
if (NOT HAVE_DARLINGHOST_AUDIO)
	find_package(PulseAudio REQUIRED)
endif ()

include_directories(
	${FFMPEG_INCLUDE_DIR}
	${PULSEAUDIO_INCLUDE_DIRS}
)
add_definitions(-DHAVE_AV_FRAME_ALLOC=1)

# FFmpeg is optional at run time: see FFmpegAvailability.h
wrap_elf(swresample libswresample.so OPTIONAL darling_swresample_available)
wrap_elf(avcodec libavcodec.so OPTIONAL darling_avcodec_available)
wrap_elf(avformat libavformat.so OPTIONAL darling_avformat_available)
wrap_elf(avutil libavutil.so OPTIONAL darling_avutil_available)
wrap_elf(swscale libswscale.so OPTIONAL darling_swscale_available)
#wrap_elf(asound libasound.so)
if (NOT HAVE_DARLINGHOST_AUDIO)
	wrap_elf(pulse libpulse.so)
endif ()

set(FRAMEWORK_AUDIOTOOLBOX_VERSION "A")
set(FRAMEWORK_AUDIOUNIT_VERSION "A")
set(FRAMEWORK_COREAUDIO_VERSION "A")

add_subdirectory(CoreAudio)
add_subdirectory(AudioToolbox)
add_subdirectory(FluidSynth)
add_subdirectory(CoreAudioComponent)
add_subdirectory(AFAVFormatComponent)
add_subdirectory(AudioFileTools)

generate_sdk_framework(AudioToolbox
    VERSION ${FRAMEWORK_AUDIOTOOLBOX_VERSION}
    HEADER "include/AudioToolbox"
)

generate_sdk_framework(AudioUnit
    VERSION ${FRAMEWORK_AUDIOUNIT_VERSION}
    HEADER "include/AudioUnit"
)

generate_sdk_framework(CoreAudio
    VERSION ${FRAMEWORK_COREAUDIO_VERSION}
    HEADER "include/CoreAudio"
)
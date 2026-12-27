project(CoreAudio)
if (HAVE_PIPEWIRE_AUDIO)
    darling_use_pipewire()
endif ()

include_directories(BEFORE ${CMAKE_CURRENT_BINARY_DIR})

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++17")

set(coreaudio_sources
	AudioHardware.cpp
    AudioHardwareImpl.cpp
    AudioHardwareListenerRegistry.cpp
    AudioObjectListenerBlocks.cpp
    AudioDeviceIOBlocks.cpp
    AudioHardwareTapping.m
    CATapDescription.m
    HostTime.mm
    ProgramIdentity.cpp
    pulse/AudioHardwareImplPA.cpp
    pulse/AudioHardwareImplPADevice.cpp
    pulse/PADeviceRegistry.cpp
    pulse/PADeviceInfo.cpp
    pulse/AudioHardwareImplPAInput.cpp
    pulse/AudioHardwareImplPAOutput.cpp
    AudioHardwareStream.cpp
    pulse/AudioHardwareStreamPA.cpp
    pulse/AudioHardwareStreamPAInput.cpp
    pulse/AudioHardwareStreamPAOutput.cpp
    pulse/PADispatchMainLoop.cpp
)

if (HAVE_PIPEWIRE_AUDIO)
    list(APPEND coreaudio_sources
        pipewire/AudioHardwareImplPW.cpp
        pipewire/AudioHardwareStreamPW.cpp
        pipewire/AudioHardwareStreamPWInput.cpp
        pipewire/AudioHardwareStreamPWOutput.cpp
        pipewire/PWConfig.cpp
    )
endif ()

add_framework(CoreAudio
	FAT
    CURRENT_VERSION
    VERSION "A"

    SOURCES
        ${coreaudio_sources}

    DEPENDENCIES
        system
        cxx
        CoreFoundation
        Foundation
        pulse
)

if (HAVE_PIPEWIRE_AUDIO)
    # The PipeWire backend is internal to CoreAudio, so its symbols are not exported.
    set_source_files_properties(
        pipewire/AudioHardwareImplPW.cpp
        pipewire/AudioHardwareStreamPW.cpp
        pipewire/AudioHardwareStreamPWInput.cpp
        pipewire/AudioHardwareStreamPWOutput.cpp
        pipewire/PWConfig.cpp
        PROPERTIES COMPILE_OPTIONS "-fvisibility=hidden"
    )
    # the client is a host library, which also the i386 slice can call (through the host bridge)
    target_include_directories(CoreAudio PRIVATE ${CMAKE_SOURCE_DIR}/src/libpipewire/include)
    target_link_libraries(CoreAudio PRIVATE darling-pwclient)
endif ()

# The ppc slice (opt-in, see cmake/darling_ppc.cmake): the same backends, through the host bridge of the ppc
# programs (libpulse.dylib, libdarling-pwclient.dylib). What takes a Block (a Mac OS X 10.6
# interface, AudioObjectListenerBlocks.cpp and AudioDeviceIOBlocks.cpp) and the process taps (macOS 14.2) did not exist on PowerPC.
if (DARLING_PPC)
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(coreaudio_ppc_sources ${coreaudio_sources})
	list(FILTER coreaudio_ppc_sources EXCLUDE REGEX "AudioObjectListenerBlocks|AudioDeviceIOBlocks|AudioHardwareTapping|CATapDescription")
	set(coreaudio_ppc_pipewire "")
	if (HAVE_PIPEWIRE_AUDIO)
		# darling_ppc_library() drops HAVE_PIPEWIRE, as other ppc libraries have no PipeWire
		set(coreaudio_ppc_pipewire DARLING_COREAUDIO_PPC_PIPEWIRE=1)
		set(coreaudio_ppc_libs darling-pwclient)
	endif ()
	list(APPEND coreaudio_ppc_sources pulse/PAThreadMainLoop.cpp)
	list(TRANSFORM coreaudio_ppc_sources PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
	darling_ppc_library(CoreAudio
		SOURCES ${coreaudio_ppc_sources}
		DEFINITIONS ${coreaudio_ppc_pipewire}
		COMPILE_DEPENDS "${cf_ppc_mirror_dir}/corefoundation.stamp"
		INCLUDE_DIRECTORIES "${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
			"${cf_ppc_mirror_dir}/foundation-include" "${cf_ppc_mirror_dir}/foundation-include/Foundation"
			"${CMAKE_SOURCE_DIR}/src/libpipewire/include"
		COMPILE_OPTIONS -std=gnu++17 -fexceptions -frtti
		OUTPUT_NAME CoreAudio
		INSTALL_NAME /System/Library/Frameworks/CoreAudio.framework/Versions/A/CoreAudio
		COMPATIBILITY_VERSION 1.0.0
		CURRENT_VERSION 1.0.0
		LIBRARIES system cxx CoreFoundation Foundation pulse ${coreaudio_ppc_libs} gcc_s_1
		STATIC_LIBGCC)
	add_dependencies(CoreAudio_ppc cf_ppc_mirror foundation_include_ppc_mirror)
	darling_ppc_merge(CoreAudio CoreAudio)
endif ()

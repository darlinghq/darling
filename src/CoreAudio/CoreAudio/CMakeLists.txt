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

# Third backend: the host's audio through libdarlinghost (darlinghost/). It replaces pulse/ and is off by default.
# A plain option: a CMake mode that builds CoreAudio on its own sets it the same way (-DHAVE_DARLINGHOST_AUDIO=ON).
option(HAVE_DARLINGHOST_AUDIO "Build CoreAudio over libdarlinghost instead of PulseAudio" OFF)

set(coreaudio_fw_sources ${coreaudio_sources})
set(coreaudio_fw_dependencies system cxx CoreFoundation Foundation pulse)
if (HAVE_DARLINGHOST_AUDIO)
    if (HAVE_PIPEWIRE_AUDIO)
        message(FATAL_ERROR "HAVE_DARLINGHOST_AUDIO and HAVE_PIPEWIRE_AUDIO are exclusive")
    endif ()
    # Left out while it is on, until the A3 work: pulse, the block and tap sources (Foundation and libobjc), the Linux-only
    # ProgramIdentity. So Foundation is no dependency either.
    list(FILTER coreaudio_fw_sources EXCLUDE REGEX "^pulse/|AudioObjectListenerBlocks|AudioHardwareTapping|CATapDescription|ProgramIdentity")
    list(REMOVE_ITEM coreaudio_fw_dependencies pulse Foundation)
    file(GLOB coreaudio_dh_sources CONFIGURE_DEPENDS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} darlinghost/*.cpp)
    list(APPEND coreaudio_fw_sources ${coreaudio_dh_sources})
endif ()

add_framework(CoreAudio
	FAT
    CURRENT_VERSION
    VERSION "A"

    SOURCES
        ${coreaudio_fw_sources}

    DEPENDENCIES
        ${coreaudio_fw_dependencies}
)

if (HAVE_DARLINGHOST_AUDIO)
    target_compile_definitions(CoreAudio PRIVATE HAVE_DARLINGHOST_AUDIO=1)
    # libdarlinghost is a guest library, built from src/desktop-integration/darlinghost/client (tools/build_client.sh). No CMake rule
    # builds it yet: DARLINGHOST_LIBRARY names the built dylib, which keeps its install name /usr/lib/libdarlinghost.dylib.
    set(DARLINGHOST_LIBRARY "" CACHE FILEPATH "libdarlinghost.dylib for CoreAudio, with HAVE_DARLINGHOST_AUDIO")
    if (NOT DARLINGHOST_LIBRARY)
        message(FATAL_ERROR "HAVE_DARLINGHOST_AUDIO needs DARLINGHOST_LIBRARY, the built libdarlinghost.dylib")
    endif ()
    if (NOT TARGET darlinghost)
        add_library(darlinghost SHARED IMPORTED GLOBAL)
        set_target_properties(darlinghost PROPERTIES IMPORTED_LOCATION "${DARLINGHOST_LIBRARY}"
            IMPORTED_SONAME "/usr/lib/libdarlinghost.dylib"
            INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/../../desktop-integration/darlinghost/include")
    endif ()
    target_link_libraries(CoreAudio PRIVATE darlinghost)
endif ()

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
# interface, AudioObjectListenerBlocks.cpp) and the process taps (macOS 14.2) did not exist on PowerPC.
if (DARLING_PPC)
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(coreaudio_ppc_sources ${coreaudio_sources})
	if (HAVE_DARLINGHOST_AUDIO)
		list(FILTER coreaudio_ppc_sources EXCLUDE REGEX "^pulse/|AudioObjectListenerBlocks|AudioHardwareTapping|CATapDescription|ProgramIdentity")
		list(APPEND coreaudio_ppc_sources ${coreaudio_dh_sources})
		set(coreaudio_ppc_defs HAVE_DARLINGHOST_AUDIO=1)
		set(coreaudio_ppc_includes
			"${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
			"${CMAKE_CURRENT_SOURCE_DIR}/../../desktop-integration/darlinghost/include")
		set(DARLINGHOST_PPC_LIBRARY "" CACHE FILEPATH "ppc libdarlinghost.dylib stub for CoreAudio, with HAVE_DARLINGHOST_AUDIO and DARLING_PPC")
		if (NOT DARLINGHOST_PPC_LIBRARY OR NOT EXISTS "${DARLINGHOST_PPC_LIBRARY}")
			message(FATAL_ERROR "HAVE_DARLINGHOST_AUDIO with DARLING_PPC needs DARLINGHOST_PPC_LIBRARY pointing to an existing ppc libdarlinghost.dylib")
		endif ()
		set(coreaudio_ppc_dh_lib "${DARLINGHOST_PPC_LIBRARY}")
		if (NOT TARGET darlinghost_ppc)
			add_custom_target(darlinghost_ppc)
			set_target_properties(darlinghost_ppc PROPERTIES
				PPC_FILE "${coreaudio_ppc_dh_lib}"
				PPC_INTERFACE "${coreaudio_ppc_dh_lib}"
				PPC_REEXPORTED_FILES ""
				PPC_REEXPORTED_DEPS "")
		endif ()
		set(coreaudio_ppc_deps system cxx CoreFoundation darlinghost gcc_s_1)
		set(coreaudio_ppc_mirror_deps cf_ppc_mirror)
	else ()
		list(FILTER coreaudio_ppc_sources EXCLUDE REGEX "AudioObjectListenerBlocks|AudioHardwareTapping|CATapDescription")
		set(coreaudio_ppc_defs "")
		set(coreaudio_ppc_libs "")
		if (HAVE_PIPEWIRE_AUDIO)
			# darling_ppc_library() drops HAVE_PIPEWIRE, as other ppc libraries have no PipeWire
			set(coreaudio_ppc_defs DARLING_COREAUDIO_PPC_PIPEWIRE=1)
			set(coreaudio_ppc_libs darling-pwclient)
		endif ()
		list(APPEND coreaudio_ppc_sources pulse/PAThreadMainLoop.cpp)
		set(coreaudio_ppc_includes
			"${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
			"${cf_ppc_mirror_dir}/foundation-include" "${cf_ppc_mirror_dir}/foundation-include/Foundation"
			"${CMAKE_SOURCE_DIR}/src/libpipewire/include")
		set(coreaudio_ppc_deps system cxx CoreFoundation Foundation pulse ${coreaudio_ppc_libs} gcc_s_1)
		set(coreaudio_ppc_mirror_deps cf_ppc_mirror foundation_include_ppc_mirror)
	endif ()
	list(TRANSFORM coreaudio_ppc_sources PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
	darling_ppc_library(CoreAudio
		SOURCES ${coreaudio_ppc_sources}
		DEFINITIONS ${coreaudio_ppc_defs}
		COMPILE_DEPENDS "${cf_ppc_mirror_dir}/corefoundation.stamp"
		INCLUDE_DIRECTORIES ${coreaudio_ppc_includes}
		COMPILE_OPTIONS -std=gnu++17 -fexceptions -frtti
		OUTPUT_NAME CoreAudio
		INSTALL_NAME /System/Library/Frameworks/CoreAudio.framework/Versions/A/CoreAudio
		COMPATIBILITY_VERSION 1.0.0
		CURRENT_VERSION 1.0.0
		LIBRARIES ${coreaudio_ppc_deps}
		STATIC_LIBGCC)
	add_dependencies(CoreAudio_ppc ${coreaudio_ppc_mirror_deps})
	darling_ppc_merge(CoreAudio CoreAudio)
endif ()

project(AudioToolbox)

include_directories(BEFORE ${CMAKE_CURRENT_BINARY_DIR})
include_directories(
	${CMAKE_CURRENT_SOURCE_DIR}/../include
	${CMAKE_CURRENT_SOURCE_DIR}/../include/AudioToolbox
)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++17")

set(audiotoolbox_sources
	AUComponent.cpp
	AudioConverter.cpp
	AudioConverterImpl.cpp
	PCMConverter.cpp
	TimePitch.cpp
	AudioFile.cpp
	AudioQueueBase.cpp
	AudioQueue.cpp
	AudioServices.cpp
	AudioSession.cpp
	AudioQueueOutput.cpp
	AudioQueueInput.cpp
	AUGraph.cpp
	AudioComponent.mm
	AudioComponentManager.mm
	AudioCodec.cpp
	AudioFileComponent.cpp
	AudioFileFormatManager.cpp
	AudioFileStream.cpp
	ExtendedAudioFile.cpp
	AudioFormat.cpp
	MusicDevice.cpp
	MusicSequence.cpp
	MusicTrack.cpp
	MusicTrackProperties.cpp
	MusicTrackEditing.cpp
	MusicSequenceTime.cpp
	MusicPlayer.cpp
	MusicDestination.cpp
	MusicEventIterator.cpp
	AudioToolbox.cpp
	AudioToolboxPrivateFailLoud.c
	AudioHardwareService.cpp
	AUParameters.m
	ATAudioTap.m
	AUAudioUnit.m
	AUAudioUnitV2.m
	AudioUnitUtilities.cpp
)

add_framework(AudioToolbox
	FAT
	CURRENT_VERSION
    VERSION ${FRAMEWORK_AUDIOTOOLBOX_VERSION}

    SOURCES
        ${audiotoolbox_sources}

    DEPENDENCIES
        system
        cxx
		CoreFoundation
		CoreAudio
		Foundation
		CoreServices
		CoreMIDI
		objc
		avformat
		swresample
		avcodec
		avutil
)

add_framework(AudioUnit
	FAT
	CURRENT_VERSION
	VERSION ${FRAMEWORK_AUDIOUNIT_VERSION}

	SOURCES
		empty.c

	DEPENDENCIES
		AudioToolbox
)
set(AudioToolbox_BUILD ${CMAKE_CURRENT_BINARY_DIR}/AudioToolbox)

reexport(AudioUnit AudioToolbox ${AudioToolbox_BUILD})


# The ppc slice (opt-in, see cmake/darling_ppc.cmake). What takes a Block, and the parameter trees of AUAudioUnit (Mac
# OS X 10.11), did not exist on PowerPC. The decoders and the container formats are those of the host FFmpeg libraries
# (wrapped as libavcodec.dylib and the others, reached through the host bridge of the ppc programs).
if (DARLING_PPC)
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(audiotoolbox_ppc_sources ${audiotoolbox_sources})
	list(FILTER audiotoolbox_ppc_sources EXCLUDE REGEX "AUParameters|AUAudioUnit")
	list(TRANSFORM audiotoolbox_ppc_sources PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
	# The GNU Objective-C++ compiler cannot parse the headers' os objects as Objective-C classes (@interface OS_xxx): its
	# translation units see them as plain C types, as C++ ones do
	set_source_files_properties(AudioComponent.mm AudioComponentManager.mm PROPERTIES PPC_COMPILE_FLAGS "-DOS_OBJECT_HAVE_OBJC_SUPPORT=0")
	darling_ppc_library(AudioToolbox
		SOURCES ${audiotoolbox_ppc_sources}
		COMPILE_DEPENDS "${cf_ppc_mirror_dir}/corefoundation.stamp"
		INCLUDE_DIRECTORIES "${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
			"${cf_ppc_mirror_dir}/foundation-include" "${cf_ppc_mirror_dir}/foundation-include/Foundation"
		COMPILE_OPTIONS -std=gnu++17 -fexceptions -frtti
		OUTPUT_NAME AudioToolbox
		INSTALL_NAME /System/Library/Frameworks/AudioToolbox.framework/Versions/A/AudioToolbox
		COMPATIBILITY_VERSION 1.0.0
		CURRENT_VERSION 1.0.0
		LIBRARIES system cxx CoreFoundation CoreAudio Foundation CarbonCore CoreServices CoreMIDI objc
			avformat swresample avcodec avutil gcc_s_1
		STATIC_LIBGCC)
	add_dependencies(AudioToolbox_ppc cf_ppc_mirror foundation_include_ppc_mirror)
	darling_ppc_merge(AudioToolbox AudioToolbox)

	darling_ppc_library(AudioUnit
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/empty.c"
		OUTPUT_NAME AudioUnit
		INSTALL_NAME /System/Library/Frameworks/AudioUnit.framework/Versions/A/AudioUnit
		COMPATIBILITY_VERSION 1.0.0
		CURRENT_VERSION 1.0.0
		REEXPORT AudioToolbox
		LIBRARIES system
		STATIC_LIBGCC)
	darling_ppc_merge(AudioUnit AudioUnit)
endif ()

if (ENABLE_TESTS)
	foreach (arch IN ITEMS x86_64 i386)
		set(exit_test audiotoolbox_component_exit_${arch})
		add_darling_executable(${exit_test} ARCHS ${arch} SOURCES
			${CMAKE_SOURCE_DIR}/tests/src/audiotoolbox_component_exit.c)
		target_link_libraries(${exit_test} AudioToolbox system)
		add_test(NAME ${exit_test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${exit_test}>)
		set_tests_properties(${exit_test} PROPERTIES TIMEOUT 90)
	endforeach ()
	foreach (arch IN LISTS DARLING_ARCHS)
		set(fail_loud_test audiotoolbox_private_fail_loud_${arch})
		add_darling_executable(${fail_loud_test} ARCHS ${arch} SOURCES
			${CMAKE_SOURCE_DIR}/tests/src/audiotoolbox_private_fail_loud.c)
		target_link_libraries(${fail_loud_test} system)
		add_dependencies(${fail_loud_test} AudioToolbox)
		add_test(NAME ${fail_loud_test} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${fail_loud_test}>)
		set_tests_properties(${fail_loud_test} PROPERTIES TIMEOUT 90)
	endforeach ()
endif ()

project(CarbonSound)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(SUBFRAMEWORK_VERSION "A")

generate_sdk_subframework(CarbonSound
	BASE_PATH ${carbon_sdk_path}
	VERSION ${SUBFRAMEWORK_VERSION}
	HEADER "include/CarbonSound"
)

add_framework(CarbonSound
	FAT
	CURRENT_VERSION
	VERSION ${SUBFRAMEWORK_VERSION}
	PARENT "Carbon"

	SOURCES
		src/SoundManager.cpp
		src/SoundHeaders.cpp
		src/SoundConverter.cpp
		src/SoundCompression.cpp
		src/SoundInput.cpp
		src/SoundFilePlay.cpp

	DEPENDENCIES
		CoreAudio
		AudioToolbox
		CoreFoundation
		CoreServices
		system
		cxx
)

if (ENABLE_TESTS AND "i386" IN_LIST DARLING_ARCHS)
	# The byte order of 'snd ' resources; nothing is played
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(sound_manager_resource_order ARCHS i386 SOURCES ${CMAKE_SOURCE_DIR}/tests/src/sound_manager_resource_order.c)
	target_link_libraries(sound_manager_resource_order Carbon CoreGraphics CoreFoundation)
	add_test(NAME sound_manager_resource_order COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:sound_manager_resource_order>)
	set_tests_properties(sound_manager_resource_order PROPERTIES TIMEOUT 90)

	# freqDurationCmd and restCmd; the null output paces the channel when there is no sound server
	add_darling_executable(sound_manager_freq_duration_cmd ARCHS i386 SOURCES ${CMAKE_SOURCE_DIR}/tests/src/sound_manager_freq_duration_cmd.c)
	target_link_libraries(sound_manager_freq_duration_cmd Carbon CoreGraphics CoreFoundation)
	add_test(NAME sound_manager_freq_duration_cmd COMMAND ${CMAKE_COMMAND} -E env PULSE_SERVER=/nonexistent ${DARLING_TEST_RUNNER} $<TARGET_FILE:sound_manager_freq_duration_cmd>)
	set_tests_properties(sound_manager_freq_duration_cmd PROPERTIES TIMEOUT 90)
	# callbacks of several channels, and channels disposed of while they wait for one another
	add_darling_executable(sound_manager_interrupt_level ARCHS i386 SOURCES ${CMAKE_SOURCE_DIR}/tests/src/sound_manager_interrupt_level.c)
	target_link_libraries(sound_manager_interrupt_level Carbon CoreFoundation)
	add_test(NAME sound_manager_interrupt_level COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:sound_manager_interrupt_level>)
	set_tests_properties(sound_manager_interrupt_level PROPERTIES TIMEOUT 90)

	add_darling_executable(sound_manager_small_buffers ARCHS i386 SOURCES ${CMAKE_SOURCE_DIR}/tests/src/sound_manager_small_buffers.c)
	target_link_libraries(sound_manager_small_buffers Carbon CoreFoundation)
	add_test(NAME sound_manager_small_buffers COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:sound_manager_small_buffers>)
	set_tests_properties(sound_manager_small_buffers PROPERTIES TIMEOUT 90)
endif ()

# The ppc slice (opt-in, see cmake/darling_ppc.cmake)
if (DARLING_PPC)
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(carbonsound_ppc_sources src/SoundManager.cpp src/SoundHeaders.cpp src/SoundConverter.cpp src/SoundCompression.cpp src/SoundInput.cpp src/SoundFilePlay.cpp)
	list(TRANSFORM carbonsound_ppc_sources PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
	darling_ppc_library(CarbonSound
		SOURCES ${carbonsound_ppc_sources}
		COMPILE_DEPENDS "${cf_ppc_mirror_dir}/corefoundation.stamp"
		INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/include"
			"${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
		OUTPUT_NAME CarbonSound
		INSTALL_NAME /System/Library/Frameworks/Carbon.framework/Versions/A/Frameworks/CarbonSound.framework/Versions/A/CarbonSound
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		# libgcc_s.1: the unwinder of C++ code for Mac OS X 10.5 (_Unwind_Resume)
		LIBRARIES system cxx CoreFoundation CoreServices AudioToolbox CoreAudio gcc_s_1
		STATIC_LIBGCC)
	add_dependencies(CarbonSound_ppc cf_ppc_mirror)
	darling_ppc_merge(CarbonSound CarbonSound)
endif ()

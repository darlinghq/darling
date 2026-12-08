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
		src/SoundInput.cpp

	DEPENDENCIES
		CoreAudio
		AudioToolbox
		CoreFoundation
		CoreServices
		system
		cxx
)

# The ppc slice (opt-in, see cmake/darling_ppc.cmake). AudioToolbox and CoreAudio have no ppc slices yet: there the
# Sound Manager has no output device (see SoundManager.cpp)
if (DARLING_PPC)
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(carbonsound_ppc_sources src/SoundManager.cpp src/SoundHeaders.cpp src/SoundConverter.cpp src/SoundInput.cpp)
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
		LIBRARIES system cxx CoreFoundation CoreServices gcc_s_1
		STATIC_LIBGCC)
	add_dependencies(CarbonSound_ppc cf_ppc_mirror)
	darling_ppc_merge(CarbonSound CarbonSound)
endif ()

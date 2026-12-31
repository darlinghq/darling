project(CoreAudioComponent)
include(darling_bundle)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fvisibility=hidden")
add_definitions(-DCA_BASIC_AU_FEATURES=1)
include_directories(BEFORE ${CMAKE_CURRENT_BINARY_DIR})

include_directories(
	${CMAKE_CURRENT_SOURCE_DIR}/PublicUtility
	${CMAKE_CURRENT_SOURCE_DIR}/AUPublic/AUBase
	${CMAKE_CURRENT_SOURCE_DIR}/AUPublic/Utility
	${CMAKE_CURRENT_SOURCE_DIR}/AUPublic/OtherBases
)

set(component_sources
	AUPublic/AUBase/AUBase.cpp
	AUPublic/AUBase/AUDispatch.cpp
	AUPublic/AUBase/AUInputElement.cpp
	AUPublic/AUBase/AUOutputElement.cpp
	AUPublic/AUBase/AUPlugInDispatch.cpp
	AUPublic/AUBase/AUScopeElement.cpp
	AUPublic/AUBase/ComponentBase.cpp
	AUPublic/OtherBases/AUEffectBase.cpp
	AUPublic/Utility/AUBuffer.cpp
	PublicUtility/CAAudioChannelLayout.cpp
	PublicUtility/CAAudioChannelLayoutObject.cpp
	PublicUtility/CABufferList.cpp
	PublicUtility/CADebugger.cpp
	PublicUtility/CAStreamBasicDescription.cpp
	PublicUtility/CAHostTimeBase.cpp
	PublicUtility/CAVectorUnit.cpp
	AUHAL.cpp
	AURingBuffer.cpp
	AUConverterUnit.cpp
	MixerSum.cpp
	AUMixerUnit.cpp
	SystemOutputAU.cpp
	MatrixMixerAU.cpp
	DefaultOutputAU.cpp
	VoiceProcessingAU.cpp
	GenericOutputAU.cpp
	GraphicEQUnit.cpp
	DynamicsProcessorUnit.cpp
)

add_darling_bundle(CoreAudioComponent "" ${component_sources} DLSSynth.cpp)
target_include_directories(CoreAudioComponent PRIVATE ${FLUIDSYNTH_INCLUDE_DIRS})
target_link_libraries(CoreAudioComponent
	AudioToolbox
	CoreAudio
	cxx
	system
	CoreFoundation
	CoreServices
	fluidsynth
)
set_target_properties(CoreAudioComponent PROPERTIES OUTPUT_NAME "CoreAudio" PREFIX "" SUFFIX "")
install(TARGETS CoreAudioComponent DESTINATION libexec/darling/System/Library/Components/CoreAudio.component/Contents/MacOS)
install(FILES Info.plist DESTINATION libexec/darling/System/Library/Components/CoreAudio.component/Contents)
install(FILES CoreAudio.rsrc DESTINATION libexec/darling/System/Library/Components/CoreAudio.component/Contents/Resources)

# The ppc slice of the component (opt-in, see cmake/darling_ppc.cmake): a bundle, which the Component Manager of
# the ppc programs loads (the resource file has the entry points of the PowerPC platform)
if (DARLING_PPC)
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(component_ppc_sources ${component_sources} DLSSynth.cpp)
	list(TRANSFORM component_ppc_sources PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
	darling_ppc_library(CoreAudioComponent
		SOURCES ${component_ppc_sources}
		COMPILE_DEPENDS "${cf_ppc_mirror_dir}/corefoundation.stamp"
		INCLUDE_DIRECTORIES "${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
			${FLUIDSYNTH_INCLUDE_DIRS}
		COMPILE_OPTIONS -std=gnu++17 -fexceptions -frtti -fvisibility=hidden
		OUTPUT_NAME CoreAudio
		BUNDLE
		LIBRARIES system cxx CoreFoundation AudioToolbox CoreAudio fluidsynth gcc_s_1
		STATIC_LIBGCC)
	add_dependencies(CoreAudioComponent_ppc cf_ppc_mirror)
	darling_ppc_merge(CoreAudioComponent CoreAudioComponent)
endif ()

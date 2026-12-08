project(AFAVFormatComponent)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fvisibility=hidden")
include_directories(BEFORE ${CMAKE_CURRENT_BINARY_DIR})

include_directories(
	${CMAKE_CURRENT_SOURCE_DIR}/PublicUtility
	${CMAKE_CURRENT_SOURCE_DIR}/AFPublic
	${CMAKE_CURRENT_SOURCE_DIR}/AUPublic/AUBase
)

set(component_sources
	AFPublic/AudioFileComponentBase.cpp
	AFPublic/AudioFileFormat.cpp
	AFPublic/AudioFileObject.cpp
	AFPublic/CompressedPacketTable.cpp
	AFPublic/DataSource.cpp
	AUPublic/AUBase/ComponentBase.cpp
	PublicUtility/CACFDictionary.cpp
	AudioFileAVFormat.cpp
	AudioFileNativeFormat.cpp
	AudioFileFormatGeneric.cpp
	AudioFileFormats.cpp
)

add_darling_bundle(AFAVFormatComponent "" ${component_sources})
target_link_libraries(AFAVFormatComponent
	AudioToolbox
	cxx
	system
	CoreFoundation
	avformat
	avcodec
	avutil
)
set_target_properties(AFAVFormatComponent PROPERTIES OUTPUT_NAME "AFAVFormat" PREFIX "" SUFFIX "")
install(TARGETS AFAVFormatComponent DESTINATION libexec/darling/System/Library/Components/AFAVFormat.component/Contents/MacOS)
install(FILES Info.plist DESTINATION libexec/darling/System/Library/Components/AFAVFormat.component/Contents)

# The ppc slice of the component (opt-in, see cmake/darling_ppc.cmake): a bundle, which AudioFile loads
if (DARLING_PPC)
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(component_ppc_sources ${component_sources})
	list(TRANSFORM component_ppc_sources PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
	darling_ppc_library(AFAVFormatComponent
		SOURCES ${component_ppc_sources}
		COMPILE_DEPENDS "${cf_ppc_mirror_dir}/corefoundation.stamp"
		INCLUDE_DIRECTORIES "${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
		COMPILE_OPTIONS -std=gnu++17 -fexceptions -frtti -fvisibility=hidden
		OUTPUT_NAME AFAVFormat
		BUNDLE
		LIBRARIES system cxx CoreFoundation AudioToolbox avformat avcodec avutil gcc_s_1
		STATIC_LIBGCC)
	add_dependencies(AFAVFormatComponent_ppc cf_ppc_mirror)
	darling_ppc_merge(AFAVFormatComponent AFAVFormatComponent)
endif ()

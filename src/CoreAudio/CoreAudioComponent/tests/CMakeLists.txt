# Copyright (C) 2026 Lubos Dolezel

cmake_minimum_required(VERSION 3.16)
project(VoiceProcessorTest LANGUAGES C CXX)

# Host tests of the voice processing unit's signal processing:
# cmake -S . -B <build directory> -DCMAKE_BUILD_TYPE=Release && cmake --build <build directory> && ctest --test-dir <build directory>
set(SPEEXDSP_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../external/speexdsp" CACHE PATH
	"Read-only SpeexDSP source tree")
set(speex_include "${CMAKE_CURRENT_BINARY_DIR}/speex-include")
file(GENERATE OUTPUT "${speex_include}/speexdsp_config_types.h" CONTENT [=[
/* Copyright (C) 2026 Lubos Dolezel */
#ifndef VP_SPEEXDSP_CONFIG_TYPES_H
#define VP_SPEEXDSP_CONFIG_TYPES_H

#include <stdint.h>

typedef int16_t spx_int16_t;
typedef uint16_t spx_uint16_t;
typedef int32_t spx_int32_t;
typedef uint32_t spx_uint32_t;

#endif
]=])

set(speex_src "${SPEEXDSP_SOURCE_DIR}/libspeexdsp")
add_library(speexdsp STATIC
	"${speex_src}/mdf.c"
	"${speex_src}/preprocess.c"
	"${speex_src}/filterbank.c"
	"${speex_src}/resample.c"
	"${speex_src}/fftwrap.c"
	"${speex_src}/smallft.c"
)
set_target_properties(speexdsp PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED YES)
target_compile_definitions(speexdsp PRIVATE
	FLOATING_POINT=1 USE_SMALLFT=1 VAR_ARRAYS=1 EXPORT=
	DISABLE_WARNINGS=1 DISABLE_NOTIFICATIONS=1 RELEASE=1
)
target_include_directories(speexdsp PUBLIC "${SPEEXDSP_SOURCE_DIR}/include" "${speex_include}")
target_link_libraries(speexdsp PUBLIC m)

find_package(Threads REQUIRED)
add_executable(VoiceProcessorTest VoiceProcessorTest.cpp ../VoiceProcessor.cpp)
target_compile_features(VoiceProcessorTest PRIVATE cxx_std_17)
set_target_properties(VoiceProcessorTest PROPERTIES CXX_EXTENSIONS OFF)
target_compile_options(VoiceProcessorTest PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(VoiceProcessorTest PRIVATE speexdsp Threads::Threads)
# Wrap the host's allocation symbols while leaving sanitizer interception in place.
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
	set(new_size_code m)
else()
	set(new_size_code j)
endif()
target_compile_definitions(VoiceProcessorTest PRIVATE VP_NEW_SIZE_CODE=${new_size_code})
target_link_options(VoiceProcessorTest PRIVATE
	-Wl,-z,now,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=aligned_alloc,--wrap=posix_memalign
)
foreach(kind IN ITEMS nw na)
	foreach(suffix IN ITEMS "" St11align_val_t RKSt9nothrow_t St11align_val_tRKSt9nothrow_t)
		target_link_options(VoiceProcessorTest PRIVATE "-Wl,--wrap=_Z${kind}${new_size_code}${suffix}")
	endforeach()
endforeach()

enable_testing()
foreach(suite IN ITEMS echo drift jitter-drift talk-restart mic edges threads cpu)
	add_test(NAME voice-processor-${suite} COMMAND VoiceProcessorTest "${suite}")
	set_tests_properties(voice-processor-${suite} PROPERTIES TIMEOUT 59)
endforeach()

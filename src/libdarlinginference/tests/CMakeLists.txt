# Copyright (C) 2026 Lubos Dolezel
# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.19)
project(darling-inference-tests C CXX)
enable_testing()

set(inference ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(resources ${inference}/../frameworks/Vision/Resources)
set(fixtures
    portrait.rgb
    general-ramp.u16 general-noise.u16 general-portrait.u16
    landscape-ramp.u16 landscape-noise.u16 landscape-portrait.u16
)
set_source_files_properties(${fixtures} PROPERTIES HEADER_FILE_ONLY TRUE)

add_library(inference_host STATIC
    ${inference}/src/model.cpp
    ${inference}/src/cpu.cpp
    ${inference}/src/model.h
    ${inference}/include/darlinginference/inference.h
)
target_include_directories(inference_host PUBLIC ${inference}/include)
target_compile_features(inference_host PUBLIC cxx_std_17)
target_compile_options(inference_host PRIVATE -Wall -Wextra -Werror -fvisibility=hidden -fvisibility-inlines-hidden)
# -pthread, not find_package(Threads): see src/libpef/tests/CMakeLists.txt (FindThreads can fail under the Darwin target flags).
target_compile_options(inference_host PUBLIC -pthread)
target_link_options(inference_host PUBLIC -pthread)

add_executable(test_inference test_inference.cpp ${fixtures} README.md)
target_compile_options(test_inference PRIVATE -Wall -Wextra -Werror)
target_link_libraries(test_inference PRIVATE inference_host)

add_test(NAME inference_accuracy
    COMMAND test_inference accuracy ${resources} ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME inference_damaged
    COMMAND test_inference damaged ${resources} ${CMAKE_CURRENT_BINARY_DIR}/damaged.pseg)

set(vision_sampling ${inference}/../frameworks/Vision/src)
add_executable(test_image_sampling
    test_image_sampling.cpp
    ${vision_sampling}/VNImageSampling.c
    ${vision_sampling}/VNImageSampling.h
)
target_include_directories(test_image_sampling PRIVATE ${vision_sampling})
target_compile_options(test_image_sampling PRIVATE -Wall -Wextra -Werror)
target_link_libraries(test_image_sampling PRIVATE inference_host)
add_test(NAME vision_image_sampling COMMAND test_image_sampling)

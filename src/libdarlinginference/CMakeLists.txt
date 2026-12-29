# Copyright (C) 2026 Lubos Dolezel
# SPDX-License-Identifier: GPL-3.0-or-later
project(libdarlinginference)

add_darling_static_library(darling_inference FAT SOURCES
    src/model.cpp
    src/cpu.cpp
    src/model.h
    include/darlinginference/inference.h
    tools/pack_model.py
)
target_include_directories(darling_inference PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
# The C++ headers of libc++, ahead of the C headers they wrap.
target_include_directories(darling_inference BEFORE PRIVATE ${CMAKE_SOURCE_DIR}/src/external/libcxx/include)
target_compile_options(darling_inference PRIVATE -std=c++17 -O3 -fvisibility=hidden -fvisibility-inlines-hidden)

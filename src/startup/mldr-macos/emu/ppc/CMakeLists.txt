# SPDX-License-Identifier: GPL-3.0-only
# Standalone build of the macOS arm64 PPC host harness. Not part of Darling's own build.
# -DDOLPHIN_PPC_DIR=<patched darling-dolphin-ppc checkout> -DDARLING_SRC=<this repo's src/> (for emu_ppc_backend.h)
cmake_minimum_required(VERSION 3.20)
project(macos-ppc C CXX)
add_subdirectory(${DOLPHIN_PPC_DIR} dolphin-ppc EXCLUDE_FROM_ALL)
add_executable(ppc_host ${CMAKE_CURRENT_SOURCE_DIR}/ppc_host.c ${CMAKE_CURRENT_SOURCE_DIR}/darwin_ppc.cpp)
set_target_properties(ppc_host PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
target_include_directories(ppc_host PRIVATE ${DARLING_SRC}/startup/mldr/emu/ppc)
target_link_libraries(ppc_host PRIVATE dolphin-ppc)

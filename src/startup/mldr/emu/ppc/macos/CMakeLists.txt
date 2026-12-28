# SPDX-License-Identifier: GPL-3.0-only
# Standalone build of the macOS arm64 PPC host harness. Not part of Darling's own build.
# -DDOLPHIN_PPC_DIR=<patched darling-dolphin-ppc checkout> -DDARLING_SRC=<this repo's src/> (for emu_ppc_backend.h)
cmake_minimum_required(VERSION 3.20)
project(macos-ppc C CXX)
add_subdirectory(${DOLPHIN_PPC_DIR} dolphin-ppc EXCLUDE_FROM_ALL)
add_executable(ppc_host ${CMAKE_CURRENT_SOURCE_DIR}/ppc_host.c ${CMAKE_CURRENT_SOURCE_DIR}/darwin_ppc.cpp)
set_target_properties(ppc_host PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
target_include_directories(ppc_host PRIVATE ${DARLING_SRC}/startup/mldr/emu/ppc ${DARLING_SRC}/startup/mldr/macos)
target_link_libraries(ppc_host PRIVATE dolphin-ppc)

# ppcg_host: ppc guests on our private libSystem (tests/mldr/macos/ppcguest); PPCG_HOST_SRC and PPCG_MLDR_DIR let the mutation probes swap sources.
set(PPCG_HOST_SRC "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../../tests/mldr/macos/ppcguest/ppcg_host.c" CACHE FILEPATH "ppcg_host source")
set(PPCG_MLDR_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../macos" CACHE PATH "mapper, binder, gmem and ppc_mach sources")
set(PPCG_MLDR_SRCS ${PPCG_MLDR_DIR}/macho_map.c ${PPCG_MLDR_DIR}/gmem.c ${PPCG_MLDR_DIR}/binder.c)
set_source_files_properties(${PPCG_MLDR_SRCS} PROPERTIES COMPILE_OPTIONS "-fno-builtin;-ffreestanding;-fno-stack-protector")
add_executable(ppcg_host ${PPCG_HOST_SRC} ${PPCG_MLDR_SRCS} ${PPCG_MLDR_DIR}/guest_sys.c ${PPCG_MLDR_DIR}/winalloc.c ${PPCG_MLDR_DIR}/ppc_mach.c ${CMAKE_CURRENT_SOURCE_DIR}/darwin_ppc.cpp)
set_target_properties(ppcg_host PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
target_include_directories(ppcg_host PRIVATE ${DARLING_SRC}/startup/mldr/emu/ppc ${PPCG_MLDR_DIR} ${DARLING_SRC}/startup/mldr)
target_link_libraries(ppcg_host PRIVATE dolphin-ppc)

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
add_executable(ppcg_host ${PPCG_HOST_SRC} ${PPCG_MLDR_SRCS} ${PPCG_MLDR_DIR}/guest_sys.c ${PPCG_MLDR_DIR}/ppc_mach.c ${CMAKE_CURRENT_SOURCE_DIR}/darwin_ppc.cpp)
set_target_properties(ppcg_host PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
target_include_directories(ppcg_host PRIVATE ${DARLING_SRC}/startup/mldr/emu/ppc ${PPCG_MLDR_DIR} ${DARLING_SRC}/startup/mldr)
target_link_libraries(ppcg_host PRIVATE dolphin-ppc)

# The hostlib bridge in ppcg_host (tests/mldr/macos/ppcguest/ppcg_bridge.h), with the test provider in the executable
# (trivial.c, the table gen/trivial.c). Off by default: a host built without it has no bridge code. run.sh takes no cmake
# arguments, so PPCG_HOST_BRIDGE_TEST=1 in the environment turns it on as well.
option(PPCG_HOST_BRIDGE_TEST "ppcg_host with the hostlib bridge and the test provider" OFF)
if (PPCG_HOST_BRIDGE_TEST OR "$ENV{PPCG_HOST_BRIDGE_TEST}" STREQUAL "1")
	set(PPCG_HL_DIR ${PPCG_MLDR_DIR}/hostlib)
	set(PPCG_HL_TEST_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../../tests/mldr/macos/hostlib")
	target_sources(ppcg_host PRIVATE ${PPCG_HL_DIR}/hl_flat.c ${PPCG_HL_DIR}/hl_abi.c ${PPCG_HL_DIR}/hl_host.c ${PPCG_HL_DIR}/hl_bind.c
		${PPCG_HL_TEST_DIR}/gen/trivial.c ${PPCG_HL_TEST_DIR}/trivial.c
		${CMAKE_CURRENT_SOURCE_DIR}/../../hostlib/gen/m68k_bridge.c ${PPCG_HL_TEST_DIR}/m68k_fake.c)
	set_source_files_properties(${PPCG_HL_TEST_DIR}/gen/trivial.c ${CMAKE_CURRENT_SOURCE_DIR}/../../hostlib/gen/m68k_bridge.c PROPERTIES COMPILE_OPTIONS -Wno-missing-field-initializers)
	target_compile_definitions(ppcg_host PRIVATE HL_BRIDGE_TEST)
endif()

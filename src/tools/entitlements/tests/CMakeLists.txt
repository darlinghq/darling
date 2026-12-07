# SPDX-License-Identifier: GPL-3.0-only
# Host test of the entitlements DER encoder, run with ctest. It is built with the build machine's
# compiler and needs no Darling build.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	cmake_minimum_required(VERSION 3.13)
endif()
project(entitlements-tests C)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	enable_testing()
endif()

add_executable(test_entitlements_der ${CMAKE_CURRENT_SOURCE_DIR}/entitlements_der.c ${CMAKE_CURRENT_SOURCE_DIR}/../entitlements-der.c)
target_compile_options(test_entitlements_der PRIVATE -std=c99 -Wall -Wextra -Wpedantic)
add_test(NAME entitlements_der COMMAND test_entitlements_der)

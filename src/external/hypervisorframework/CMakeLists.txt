# Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
#
# CMakeLists.txt — Hypervisor.framework (portable reimplementation)
#
# Two 64-bit slices, each with the backend its host can actually back:
#
#   arm64   Linux: hv_backend_linux.c (KVM ONE_REG + in-kernel vGICv3)
#   x86_64  Linux: hv_backend_linux_x86.c (KVM x86 VMCS/registers/MSRs)
#
# On macOS both slices use hv_backend_macos.c, the no-device contract harness
# (macOS has no /dev/kvm).
#
# Every backend translation unit carries its own slice guard and the guards
# are complements, so exactly one of them is non-empty on any target.
#
cmake_minimum_required(VERSION 3.16)
project(Hypervisor LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

#
# Sources.  All translation units are compiled on every platform; the slice
# guards make the ones for another architecture compile to an empty object.
#
set(HV_PUBLIC_HEADERS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Hypervisor)

set(HV_SOURCES
    Hypervisor/hv_core.c
    Hypervisor/hv_gic.c
    Hypervisor/hv_x86_core.c
    Hypervisor/hv_backend_linux.c
    Hypervisor/hv_backend_linux_x86.c
    Hypervisor/hv_backend_macos.c
)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(HV_BACKEND "kvm (arm64 / x86_64)")
elseif(APPLE)
    set(HV_BACKEND "macos-contract (no device)")
else()
    message(FATAL_ERROR
        "Unsupported platform '${CMAKE_SYSTEM_NAME}'. "
        "This framework targets Linux (KVM) and macOS (contract harness).")
endif()

message(STATUS "Hypervisor.framework backend: ${HV_BACKEND}")

#
# The vendored Linux UAPI subset is selected by preprocessor per slice:
# vendor/linux-uapi/asm/kvm.h redirects to vendor/linux-uapi-x86/asm/kvm.h
# when __x86_64__ is defined, so one include path serves both slices and the
# host's own architecture headers never leak into a cross-build.
#
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    include_directories(BEFORE ${CMAKE_CURRENT_SOURCE_DIR}/vendor/linux-uapi)
endif()

#
# Library.
#
if(APPLE)
    add_library(Hypervisor SHARED ${HV_SOURCES})
    set_target_properties(Hypervisor PROPERTIES
        FRAMEWORK TRUE
        FRAMEWORK_VERSION A
        MACOSX_FRAMEWORK_IDENTIFIER com.bybycompany.Hypervisor
        PUBLIC_HEADER "${HV_PUBLIC_HEADERS_DIR}/Hypervisor.h"
        MACOSX_RPATH TRUE)
    target_include_directories(Hypervisor PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/Hypervisor)
else()
    add_library(Hypervisor SHARED ${HV_SOURCES})
    set_target_properties(Hypervisor PROPERTIES
        OUTPUT_NAME Hypervisor
        VERSION 1.0.0
        SOVERSION 1)
    target_include_directories(Hypervisor PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/Hypervisor)
endif()

target_include_directories(Hypervisor PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Hypervisor)

set_target_properties(Hypervisor PROPERTIES
    C_VISIBILITY_PRESET hidden)

target_compile_options(Hypervisor PRIVATE
    -Wall -Wextra -Wno-unused-parameter)

find_package(Threads REQUIRED)
target_link_libraries(Hypervisor PRIVATE Threads::Threads)

# Public headers land in the framework/module for consumers.
target_include_directories(Hypervisor PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Hypervisor>)

#
# Tests.  Each slice has its own API surface, so the suite source is selected
# by the target architecture.
#
enable_testing()

if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$")
    set(HV_TEST_SOURCE tests/test_hypervisor_x86.c)
else()
    set(HV_TEST_SOURCE tests/test_hypervisor.c)
endif()

add_executable(test_hypervisor ${HV_TEST_SOURCE})
target_include_directories(test_hypervisor PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Hypervisor
    ${CMAKE_CURRENT_SOURCE_DIR}/tests)
target_link_libraries(test_hypervisor PRIVATE Hypervisor Threads::Threads)

add_test(NAME hypervisor_suite COMMAND test_hypervisor)

# The KVM end-to-end test only means something on Linux with /dev/kvm.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_test(NAME kvm_device_available
             COMMAND ${CMAKE_COMMAND} -E test -e /dev/kvm)
    set_tests_properties(kvm_device_available PROPERTIES
        SKIP_RETURN_CODE 1)
endif()

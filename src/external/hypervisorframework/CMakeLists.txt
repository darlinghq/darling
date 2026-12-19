#
# CMakeLists.txt — Hypervisor.framework (portable reimplementation)
#
# Primary target: arm64 Linux with KVM, producing libHypervisor.so.
# Secondary target: macOS, producing Hypervisor.framework (a contract harness;
# macOS has no /dev/kvm).
#
cmake_minimum_required(VERSION 3.16)
project(Hypervisor LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

#
# Sources.
#
set(HV_PUBLIC_HEADERS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Hypervisor)

set(HV_SOURCES
    Hypervisor/hv_core.c
    Hypervisor/hv_gic.c
)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    list(APPEND HV_SOURCES Hypervisor/hv_backend_linux.c)
    set(HV_BACKEND "kvm")
elseif(APPLE)
    list(APPEND HV_SOURCES Hypervisor/hv_backend_macos.c)
    set(HV_BACKEND "macos-contract")
else()
    message(FATAL_ERROR
        "Unsupported platform '${CMAKE_SYSTEM_NAME}'. "
        "This framework targets arm64 Linux (KVM) and macOS (contract harness).")
endif()

message(STATUS "Hypervisor.framework backend: ${HV_BACKEND}")

# Prefer the system's kernel headers. Only if the system does not provide them
# do we fall back to the vendored UAPI subset. The check must run *without* the
# vendored directory on the include path, otherwise it always succeeds and the
# fallback could never engage.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    include(CheckIncludeFile)
    check_include_file("linux/kvm.h" HAVE_SYSTEM_LINUX_KVM_H)

    if(NOT HAVE_SYSTEM_LINUX_KVM_H)
        message(STATUS "System linux/kvm.h not found; using vendored Linux UAPI headers")
        include_directories(${CMAKE_CURRENT_SOURCE_DIR}/vendor/linux-uapi)
    else()
        message(STATUS "Using system Linux kernel headers")
    endif()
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
# Tests.
#
enable_testing()

add_executable(test_hypervisor tests/test_hypervisor.c)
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
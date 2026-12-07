# SPDX-License-Identifier: GPL-3.0-only
# Host tests of the PEF container parser, run with ctest. They are built with the build machine's
# compiler and need no Darling build.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	cmake_minimum_required(VERSION 3.13)
endif()
project(pef-tests C)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	enable_testing()
endif()

set(PEF_DIR ${CMAKE_CURRENT_SOURCE_DIR}/..)

add_library(pef_host STATIC ${PEF_DIR}/pef.c ${PEF_DIR}/pef_pidata.c ${PEF_DIR}/pef_loader.c ${PEF_DIR}/pef_reloc.c ${PEF_DIR}/pef_prepare.c ${PEF_DIR}/pef_exports.c)
target_include_directories(pef_host PUBLIC ${PEF_DIR}/include)
target_compile_options(pef_host PRIVATE -std=c99 -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion)

add_executable(test_pef_container ${CMAKE_CURRENT_SOURCE_DIR}/pef_container.c)
target_compile_options(test_pef_container PRIVATE -std=c99 -Wall -Wextra -Wpedantic)
target_link_libraries(test_pef_container PRIVATE pef_host)
add_test(NAME pef_container COMMAND test_pef_container)

add_executable(test_pef_pidata ${CMAKE_CURRENT_SOURCE_DIR}/pef_pidata.c)
target_compile_options(test_pef_pidata PRIVATE -std=c99 -Wall -Wextra -Wpedantic)
target_link_libraries(test_pef_pidata PRIVATE pef_host)
add_test(NAME pef_pidata COMMAND test_pef_pidata)
# a mutant that loops 2^32 times over empty counts must fail, not just run slowly
set_tests_properties(pef_pidata PROPERTIES TIMEOUT 1)
add_executable(test_pef_loader ${CMAKE_CURRENT_SOURCE_DIR}/pef_loader.c)
target_compile_options(test_pef_loader PRIVATE -std=c99 -Wall -Wextra -Wpedantic)
target_link_libraries(test_pef_loader PRIVATE pef_host)
add_test(NAME pef_loader COMMAND test_pef_loader)
add_executable(test_pef_reloc ${CMAKE_CURRENT_SOURCE_DIR}/pef_reloc.c)
target_compile_options(test_pef_reloc PRIVATE -std=c99 -Wall -Wextra -Wpedantic)
target_link_libraries(test_pef_reloc PRIVATE pef_host)
add_test(NAME pef_reloc COMMAND test_pef_reloc)

add_executable(test_pef_prepare ${CMAKE_CURRENT_SOURCE_DIR}/pef_prepare.c)
target_compile_options(test_pef_prepare PRIVATE -std=c99 -Wall -Wextra -Wpedantic)
target_include_directories(test_pef_prepare PRIVATE ${PEF_DIR})
target_link_libraries(test_pef_prepare PRIVATE pef_host)
add_test(NAME pef_prepare COMMAND test_pef_prepare)

add_executable(test_pef_exports ${CMAKE_CURRENT_SOURCE_DIR}/pef_exports.c)
target_compile_options(test_pef_exports PRIVATE -std=c99 -Wall -Wextra -Wpedantic)
target_link_libraries(test_pef_exports PRIVATE pef_host)
add_test(NAME pef_exports COMMAND test_pef_exports)

# The hello fixture of LaunchCFMApp (tests/ppc-cfm) through libpef; -std=c11 and the launcher include path are
# for B1b's cfm_initblock.h checks
set(CFM_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../../tests/ppc-cfm)
set(CFM_LAUNCHER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../frameworks/Carbon/LaunchCFMApp)
add_executable(test_pef_cfm_fixture ${CFM_DIR}/check_fixture.c)
target_compile_options(test_pef_cfm_fixture PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_pef_cfm_fixture PRIVATE ${CFM_DIR} ${CFM_LAUNCHER_DIR})
target_link_libraries(test_pef_cfm_fixture PRIVATE pef_host)
add_test(NAME pef_cfm_fixture COMMAND test_pef_cfm_fixture)
add_executable(make_pef_cfm_fixture ${CFM_DIR}/make_fixture.c)
target_compile_options(make_pef_cfm_fixture PRIVATE -std=c11 -Wall -Wextra -Wpedantic)

# The host-testable core of LaunchCFMApp: everything but the PowerPC thunk, on a fake of the host seam
add_library(cfm_core STATIC ${CFM_LAUNCHER_DIR}/cfm_status.c ${CFM_LAUNCHER_DIR}/cfm_layout.c
	${CFM_LAUNCHER_DIR}/cfm_resolve.c
	${CFM_LAUNCHER_DIR}/cfm_launch.c ${CFM_LAUNCHER_DIR}/cfm_run.c)
target_include_directories(cfm_core PUBLIC ${CFM_LAUNCHER_DIR})
target_compile_options(cfm_core PRIVATE -std=c11 -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion)
target_link_libraries(cfm_core PUBLIC pef_host)

add_executable(test_cfm_layout ${CFM_DIR}/check_layout.c)
target_compile_options(test_cfm_layout PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_layout PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_layout PRIVATE cfm_core)
add_test(NAME cfm_layout COMMAND test_cfm_layout)

add_executable(test_cfm_resolve ${CFM_DIR}/check_resolve.c)
target_compile_options(test_cfm_resolve PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_resolve PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_resolve PRIVATE cfm_core)
add_test(NAME cfm_resolve COMMAND test_cfm_resolve)

add_executable(test_cfm_launch ${CFM_DIR}/check_launch.c)
target_compile_options(test_cfm_launch PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_launch PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_launch PRIVATE cfm_core)
add_test(NAME cfm_launch COMMAND test_cfm_launch)

add_executable(test_cfm_run ${CFM_DIR}/check_run.c)
target_compile_options(test_cfm_run PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_run PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_run PRIVATE cfm_core)
add_test(NAME cfm_run COMMAND test_cfm_run)

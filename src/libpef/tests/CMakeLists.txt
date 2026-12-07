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

# Checks libpef against real PEF files, one file per run; not built unless asked for, not a ctest
option(PEF_BUILD_PEFCHECK "Build tools/pefcheck, the host tool that runs libpef over real PEF files" OFF)
if(PEF_BUILD_PEFCHECK)
	add_executable(pefcheck ${PEF_DIR}/tools/pefcheck.c)
	target_compile_options(pefcheck PRIVATE -std=c99 -Wall -Wextra -Wpedantic)
	target_link_libraries(pefcheck PRIVATE pef_host)
endif()

# Lists the imports of PEF files (input of tests/ppc-cfm/coverage/coverage.py); small and checked by ctest
add_executable(pefimports ${PEF_DIR}/tools/pefimports.c)
target_compile_options(pefimports PRIVATE -std=c99 -Wall -Wextra -Wpedantic)
target_link_libraries(pefimports PRIVATE pef_host)
find_program(PEF_PYTHON3 python3)
if(PEF_PYTHON3)
	add_test(NAME pefimports_fixture COMMAND ${PEF_PYTHON3} -I ${CMAKE_CURRENT_SOURCE_DIR}/pefimports_test.py
		$<TARGET_FILE:pefimports> $<TARGET_FILE:make_pef_cfm_fixture>)
	# the import-coverage report (tests/ppc-cfm/coverage) on synthetic inputs, and a mutation test of it
	set(COVERAGE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../../tests/ppc-cfm/coverage)
	add_test(NAME coverage_py COMMAND ${PEF_PYTHON3} -I ${COVERAGE_DIR}/test_coverage.py)
	add_test(NAME coverage_mutants COMMAND ${PEF_PYTHON3} -I ${COVERAGE_DIR}/test_mutants.py)
	# a mutant of the reach set that never ends must fail, not wait for the default timeout
	set_tests_properties(coverage_py PROPERTIES TIMEOUT 30)
	set_tests_properties(coverage_mutants PROPERTIES TIMEOUT 120)
endif()

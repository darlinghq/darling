# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel
#
# The parts of the Apple IIgs support that need nothing from Darling, built with the build machine's compiler for the host
# tests in tests/iigs, which ctest runs. Nothing here is installed. The directory can also be configured by itself:
#   cmake -S src/frameworks/Carbon/IIgs -B build
cmake_minimum_required(VERSION 3.16)
if (CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	project(iigs C)
	enable_testing()
endif()
get_filename_component(IIGS_TESTS ${CMAKE_CURRENT_LIST_DIR}/../../../../tests/iigs ABSOLUTE)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra -Wshadow -Wconversion)

# The memory and the 65C816 processor
add_library(iigs_cpu STATIC iigs_cpu.c iigs_machine.c)
target_include_directories(iigs_cpu PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(test_iigs_cpu_machine ${IIGS_TESTS}/check_cpu_machine.c)
target_link_libraries(test_iigs_cpu_machine PRIVATE iigs_cpu)
add_test(NAME iigs_cpu_machine COMMAND test_iigs_cpu_machine)

# A test whose tool or library is absent is still listed, and says what it needs.
function(iigs_skipped_test name reason)
	add_test(NAME ${name} COMMAND sh -c "echo 'skipped: ${reason}'; exit 77")
	set_tests_properties(${name} PROPERTIES SKIP_RETURN_CODE 77)
endfunction()

# The public single-step tests, https://github.com/SingleStepTests/65816 (MIT). They are several gigabytes and not part of
# Darling: clone them by hand and give the folder. zlib reads them plain or packed.
set(IIGS_TESTS65816_DIR "" CACHE PATH "The folder v1 of a copy of https://github.com/SingleStepTests/65816, for the test iigs_cpu_vectors")
find_package(ZLIB QUIET)
if (ZLIB_FOUND)
	add_executable(test_iigs_cpu_vectors ${IIGS_TESTS}/check_cpu_vectors.c)
	target_link_libraries(test_iigs_cpu_vectors PRIVATE iigs_cpu ZLIB::ZLIB)
	add_test(NAME iigs_cpu_vectors COMMAND test_iigs_cpu_vectors "${IIGS_TESTS65816_DIR}")
	set_tests_properties(iigs_cpu_vectors PROPERTIES SKIP_RETURN_CODE 77)
else()
	iigs_skipped_test(iigs_cpu_vectors "zlib is not installed")
endif()

# A guest program, made with the assembler and the linker of cc65 (https://cc65.github.io)
find_program(CA65 ca65)
find_program(LD65 ld65)
if (CA65 AND LD65)
	add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/cpu_arithmetic.bin
		COMMAND ${CA65} -o cpu_arithmetic.o ${IIGS_TESTS}/cpu_arithmetic.s
		COMMAND ${LD65} -C ${IIGS_TESTS}/cpu_arithmetic.cfg -o cpu_arithmetic.bin cpu_arithmetic.o
		DEPENDS ${IIGS_TESTS}/cpu_arithmetic.s ${IIGS_TESTS}/cpu_arithmetic.cfg
		WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
		VERBATIM)
	add_executable(test_iigs_cpu_arithmetic ${IIGS_TESTS}/check_cpu_arithmetic.c ${CMAKE_CURRENT_BINARY_DIR}/cpu_arithmetic.bin)
	target_link_libraries(test_iigs_cpu_arithmetic PRIVATE iigs_cpu)
	add_test(NAME iigs_cpu_arithmetic COMMAND test_iigs_cpu_arithmetic ${CMAKE_CURRENT_BINARY_DIR}/cpu_arithmetic.bin)
else()
	iigs_skipped_test(iigs_cpu_arithmetic "ca65 and ld65 (cc65) are not installed")
endif()

# The Memory Manager and the loader of OMF files
add_library(iigs_loader STATIC iigs_guest.c iigs_memory_manager.c iigs_omf.c)
target_include_directories(iigs_loader PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(test_iigs_memory_manager ${IIGS_TESTS}/check_memory_manager.c)
target_link_libraries(test_iigs_memory_manager PRIVATE iigs_loader)
add_test(NAME iigs_memory_manager COMMAND test_iigs_memory_manager contract)
add_test(NAME iigs_memory_model COMMAND test_iigs_memory_manager model)
add_test(NAME iigs_memory_model_long COMMAND test_iigs_memory_manager model-long)
set_tests_properties(iigs_memory_model_long PROPERTIES LABELS long)

find_package(Python3 QUIET COMPONENTS Interpreter)
if (Python3_Interpreter_FOUND)
	set(fixtures all-records version1 express external v2-flags v1-padding v2-padding v1-short multiple-dp)
	list(TRANSFORM fixtures REPLACE "(.+)" "${CMAKE_CURRENT_BINARY_DIR}/\\1.omf")
	add_custom_command(OUTPUT ${fixtures}
		COMMAND ${Python3_EXECUTABLE} ${IIGS_TESTS}/omf_fixtures.py ${CMAKE_CURRENT_BINARY_DIR}
		DEPENDS ${IIGS_TESTS}/omf_fixtures.py ${IIGS_TESTS}/omf_write.py
		VERBATIM)
	add_executable(test_iigs_omf ${IIGS_TESTS}/check_omf.c ${fixtures})
	target_link_libraries(test_iigs_omf PRIVATE iigs_loader)
	foreach(check contract compat fuzz fuzz-long)
		string(REPLACE - _ name iigs_omf_${check})
		add_test(NAME ${name} COMMAND test_iigs_omf ${check} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
	endforeach()
	set_tests_properties(iigs_omf_fuzz_long PROPERTIES LABELS long)
else()
	iigs_skipped_test(iigs_omf "Python 3 is not installed")
endif()

# The icons of IIgs files, which are a part of LaunchServices in Darling
set(LAUNCHSERVICES ${CMAKE_CURRENT_LIST_DIR}/../../CoreServices/src/LaunchServices)
add_executable(test_iigs_file_icons ${IIGS_TESTS}/check_file_icons.c
	${LAUNCHSERVICES}/LSIIgsIcon.c ${LAUNCHSERVICES}/LSIIgsIconFile.c)
target_compile_definitions(test_iigs_file_icons PRIVATE _GNU_SOURCE LS_IIGS_ICON_TEST)
target_include_directories(test_iigs_file_icons PRIVATE ${LAUNCHSERVICES})
# -pthread, not find_package(Threads): see src/libpef/tests/CMakeLists.txt
target_compile_options(test_iigs_file_icons PRIVATE -pthread)
target_link_options(test_iigs_file_icons PRIVATE -pthread)
add_test(NAME iigs_file_icons COMMAND test_iigs_file_icons WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(iigs_file_icons PROPERTIES SKIP_RETURN_CODE 77)

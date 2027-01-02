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

# The registers, the sound chip and the text screen
add_library(iigs_hardware STATIC iigs_hardware.c iigs_doc.c iigs_text_screen.c)
target_include_directories(iigs_hardware PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
foreach(check hardware doc text_screen)
	add_executable(test_iigs_${check} ${IIGS_TESTS}/check_${check}.c)
	target_link_libraries(test_iigs_${check} PRIVATE iigs_hardware iigs_cpu)
	add_test(NAME iigs_${check} COMMAND test_iigs_${check})
endforeach()

add_executable(test_iigs_clock ${IIGS_TESTS}/check_clock.c iigs_clock.c)
target_link_libraries(test_iigs_clock PRIVATE iigs_cpu)
add_test(NAME iigs_clock COMMAND test_iigs_clock)

add_executable(test_iigs_stick ${IIGS_TESTS}/check_stick.c iigs_stick.c)
target_link_libraries(test_iigs_stick PRIVATE iigs_hardware iigs_cpu)
add_test(NAME iigs_stick COMMAND test_iigs_stick)

add_executable(test_iigs_pad ${IIGS_TESTS}/check_pad.c iigs_pad.c)
target_link_libraries(test_iigs_pad PRIVATE iigs_hardware iigs_cpu)
add_test(NAME iigs_pad COMMAND test_iigs_pad)

# The Memory Manager and the loader of OMF files
add_library(iigs_loader STATIC iigs_guest.c iigs_memory_manager.c iigs_omf.c)
target_include_directories(iigs_loader PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(test_iigs_memory_manager ${IIGS_TESTS}/check_memory_manager.c)
target_link_libraries(test_iigs_memory_manager PRIVATE iigs_loader)
add_test(NAME iigs_memory_manager COMMAND test_iigs_memory_manager contract)
add_test(NAME iigs_memory_model COMMAND test_iigs_memory_manager model)
add_test(NAME iigs_memory_model_long COMMAND test_iigs_memory_manager model-long)
set_tests_properties(iigs_memory_model_long PROPERTIES LABELS long)

# TextEdit's storage, layout and checked guest data formats
add_executable(test_iigs_edit_text ${IIGS_TESTS}/check_edit_text.c iigs_edit_text.c iigs_edit_data.c)
target_link_libraries(test_iigs_edit_text PRIVATE iigs_loader iigs_cpu)
foreach(check contract model fuzz)
	add_test(NAME iigs_edit_${check} COMMAND test_iigs_edit_text ${check})
endforeach()

# List Manager selection, checked member storage and resource layouts
add_executable(test_iigs_list_core ${IIGS_TESTS}/check_list_core.c iigs_list_core.c iigs_control_data.c)
target_link_libraries(test_iigs_list_core PRIVATE iigs_loader iigs_cpu)
foreach(check contract model fuzz)
	add_test(NAME iigs_list_${check} COMMAND test_iigs_list_core ${check})
	set_tests_properties(iigs_list_${check} PROPERTIES TIMEOUT 60)
endforeach()

# The ProDOS types of host files
add_executable(test_iigs_file_type ${IIGS_TESTS}/check_file_type.c iigs_file_type.c)
target_include_directories(test_iigs_file_type PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME iigs_file_type COMMAND test_iigs_file_type ${IIGS_TESTS}/file_types.tsv)

find_package(Python3 QUIET COMPONENTS Interpreter)
if (Python3_Interpreter_FOUND)
	set(fixtures all-records version1 express external v2-flags v1-padding v2-padding v1-short multiple-dp startup dynamic)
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

	# The calls of guest programs into the system
	add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/iigs_calls.inc
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/iigs_calls.py
			${CMAKE_CURRENT_SOURCE_DIR}/iigs_calls.tsv ${CMAKE_CURRENT_BINARY_DIR}/iigs_calls.inc
		DEPENDS iigs_calls.py iigs_calls.tsv
		VERBATIM)
	add_library(iigs_system STATIC iigs_dispatch.c iigs_memory_tools.c iigs_tool_locator.c iigs_misc_tools.c iigs_text_tools.c iigs_loader_tools.c iigs_resource.c iigs_tool_start.c iigs_desk.c iigs_scheduler.c iigs_adb.c
		iigs_firmware.c iigs_firmware_input.c iigs_firmware_screen.c iigs_scan.c iigs_audio.c iigs_sequencer.c iigs_midi.c iigs_file_type.c iigs_os.c iigs_os_files.c
		iigs_os_control.c iigs_os_device.c iigs_os_host.c iigs_os_metadata.c iigs_os_open.c iigs_os_path.c ${CMAKE_CURRENT_BINARY_DIR}/iigs_calls.inc)
	target_include_directories(iigs_system PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
	target_link_libraries(iigs_system PUBLIC iigs_loader iigs_cpu)

	add_executable(test_iigs_dispatch ${IIGS_TESTS}/check_dispatch.c ${fixtures})
	target_link_libraries(test_iigs_dispatch PRIVATE iigs_system)
	foreach(check table frames memory guest launch registered runs)
		add_test(NAME iigs_dispatch_${check} COMMAND test_iigs_dispatch ${check} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
	endforeach()

	add_executable(test_iigs_firmware ${IIGS_TESTS}/check_firmware.c)
	target_link_libraries(test_iigs_firmware PRIVATE iigs_system iigs_hardware)
	foreach(check entries random)
		add_test(NAME iigs_firmware_${check} COMMAND test_iigs_firmware ${check})
	endforeach()

	add_executable(test_iigs_scan ${IIGS_TESTS}/check_scan.c)
	target_link_libraries(test_iigs_scan PRIVATE iigs_system iigs_hardware)
	add_test(NAME iigs_scan COMMAND test_iigs_scan)

	add_executable(test_iigs_audio ${IIGS_TESTS}/check_audio.c)
	target_link_libraries(test_iigs_audio PRIVATE iigs_system)
	foreach(check compression sequencer midi midi_sequence routines random)
		add_test(NAME iigs_audio_${check} COMMAND test_iigs_audio ${check})
	endforeach()

	add_executable(test_iigs_speech ${IIGS_TESTS}/check_speech.c iigs_speech.c)
	target_link_libraries(test_iigs_speech PRIVATE iigs_system m)
	add_test(NAME iigs_speech COMMAND test_iigs_speech)

	add_executable(test_iigs_sound ${IIGS_TESTS}/check_sound.c iigs_sound.c iigs_notes.c iigs_speech.c iigs_speech_tools.c)
	target_link_libraries(test_iigs_sound PRIVATE iigs_system iigs_hardware m)
	foreach(check calls waves notes sequence low_level speech random)
		add_test(NAME iigs_sound_${check} COMMAND test_iigs_sound ${check})
	endforeach()

	# Why a program ended
	set(end_programs ${CMAKE_CURRENT_BINARY_DIR}/end_programs)
	add_custom_command(OUTPUT ${end_programs}/made
		COMMAND ${Python3_EXECUTABLE} ${IIGS_TESTS}/end_programs.py ${end_programs}
		COMMAND ${CMAKE_COMMAND} -E touch ${end_programs}/made
		DEPENDS ${IIGS_TESTS}/end_programs.py ${IIGS_TESTS}/omf_write.py
		VERBATIM)
	add_executable(test_iigs_end ${IIGS_TESTS}/check_end.c iigs_end.c ${end_programs}/made)
	target_link_libraries(test_iigs_end PRIVATE iigs_system iigs_hardware)
	add_test(NAME iigs_end COMMAND test_iigs_end ${end_programs})

	# The arithmetic tool sets. The expected values come from the 80-bit numbers of x86 processors.
	set(packages ${CMAKE_CURRENT_LIST_DIR}/../../../startup/mldr/emu/m68k)
	set(moira ${CMAKE_CURRENT_LIST_DIR}/../../../external/moira/Moira)
	if (NOT CMAKE_SYSTEM_PROCESSOR MATCHES "x86|i.86|AMD64")
		iigs_skipped_test(iigs_math "the build machine has no x86 processor")
		iigs_skipped_test(iigs_sane "the build machine has no x86 processor")
	else()
		add_executable(test_iigs_math ${IIGS_TESTS}/check_math.c iigs_math.c)
		target_link_libraries(test_iigs_math PRIVATE iigs_system m)
		add_test(NAME iigs_math COMMAND test_iigs_math)
		if (EXISTS ${moira}/Moira.h)
			enable_language(CXX)
			add_library(iigs_sane_packages STATIC ${packages}/emu_m68k_sane.cpp ${packages}/emu_m68k_sane_dec.cpp
				${packages}/emu_m68k_sane_elems.cpp ${moira}/FPU/FpuEnv.cpp ${moira}/FPU/FpuEnvMath.cpp
				${moira}/FPU/FpuFormats.cpp ${moira}/FPU/MFloat80.cpp)
			target_include_directories(iigs_sane_packages PUBLIC ${packages} ${moira} ${moira}/..
				${CMAKE_CURRENT_LIST_DIR}/../../CoreServices/src/CarbonCore)
			target_compile_features(iigs_sane_packages PUBLIC cxx_std_20)
			target_compile_options(iigs_sane_packages PRIVATE -w)
			add_executable(test_iigs_sane ${IIGS_TESTS}/check_sane.c iigs_sane.c iigs_sane_packages.cpp)
			target_link_libraries(test_iigs_sane PRIVATE iigs_system iigs_sane_packages m)
			add_test(NAME iigs_sane COMMAND test_iigs_sane)
		else()
			iigs_skipped_test(iigs_sane "src/external/moira is not checked out")
		endif()
	endif()

	add_executable(test_iigs_tools ${IIGS_TESTS}/check_tools.c)
	target_link_libraries(test_iigs_tools PRIVATE iigs_system)
	foreach(check locator misc adb packing text random)
		add_test(NAME iigs_tools_${check} COMMAND test_iigs_tools ${check})
	endforeach()

	add_executable(test_iigs_loader_tools ${IIGS_TESTS}/check_loader_tools.c)
	target_link_libraries(test_iigs_loader_tools PRIVATE iigs_system)
	foreach(check calls launched random)
		add_test(NAME iigs_loader_${check} COMMAND test_iigs_loader_tools ${check} ${CMAKE_CURRENT_BINARY_DIR})
	endforeach()

	add_executable(test_iigs_resources ${IIGS_TESTS}/check_resources.c)
	target_link_libraries(test_iigs_resources PRIVATE iigs_system)
	foreach(check calls random)
		add_test(NAME iigs_resources_${check} COMMAND test_iigs_resources ${check} ${CMAKE_CURRENT_BINARY_DIR})
	endforeach()

	add_executable(test_iigs_scheduler ${IIGS_TESTS}/check_scheduler.c)
	target_link_libraries(test_iigs_scheduler PRIVATE iigs_system)
	add_test(NAME iigs_scheduler COMMAND test_iigs_scheduler)

	add_executable(test_iigs_desk ${IIGS_TESTS}/check_desk.c)
	target_link_libraries(test_iigs_desk PRIVATE iigs_system)
	foreach(check accessories start_tools random)
		add_test(NAME iigs_desk_${check} COMMAND test_iigs_desk ${check} ${CMAKE_CURRENT_BINARY_DIR})
	endforeach()

	add_executable(test_iigs_os ${IIGS_TESTS}/check_os.c)
	target_link_libraries(test_iigs_os PRIVATE iigs_system -Wl,--wrap=os_host_attribute -Wl,--wrap=os_host_set_attribute)
	foreach(check types written sidecar forks dates system bounds confinement names host_paths random)
		add_test(NAME iigs_os_${check} COMMAND test_iigs_os ${check} ${CMAKE_CURRENT_BINARY_DIR} ${IIGS_TESTS}/file_types.tsv)
		set_tests_properties(iigs_os_${check} PROPERTIES SKIP_RETURN_CODE 77)
	endforeach()

	add_executable(test_iigs_os_open ${IIGS_TESTS}/check_os_open.c)
	target_link_libraries(test_iigs_os_open PRIVATE iigs_system)
	foreach(check transfer positions access information levels references resources backup directory filesystem devices sessions quit
			notifications replaced)
		add_test(NAME iigs_os_open_${check} COMMAND test_iigs_os_open ${check} ${CMAKE_CURRENT_BINARY_DIR})
	endforeach()
else()
	iigs_skipped_test(iigs_omf "Python 3 is not installed")
	iigs_skipped_test(iigs_dispatch "Python 3 is not installed")
endif()

# The icons of IIgs files, which are a part of LaunchServices in Darling
set(LAUNCHSERVICES ${CMAKE_CURRENT_LIST_DIR}/../../CoreServices/src/LaunchServices)
add_executable(test_iigs_file_icons ${IIGS_TESTS}/check_file_icons.c
	${LAUNCHSERVICES}/LSIIgsIcon.c ${LAUNCHSERVICES}/LSIIgsIconFile.c iigs_file_type.c)
target_compile_definitions(test_iigs_file_icons PRIVATE _GNU_SOURCE LS_IIGS_ICON_TEST)
target_include_directories(test_iigs_file_icons PRIVATE ${LAUNCHSERVICES} ${CMAKE_CURRENT_SOURCE_DIR})
# -pthread, not find_package(Threads): see src/libpef/tests/CMakeLists.txt
target_compile_options(test_iigs_file_icons PRIVATE -pthread)
target_link_options(test_iigs_file_icons PRIVATE -pthread)
add_test(NAME iigs_file_icons COMMAND test_iigs_file_icons WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(iigs_file_icons PROPERTIES SKIP_RETURN_CODE 77)

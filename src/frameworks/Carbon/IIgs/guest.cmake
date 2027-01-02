# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel
#
# iigs_guest: the Apple IIgs support as code of the guest, with the tool sets that are built on Darling's Carbon. It is for i386 only, since
# QuickDraw and the managers of HIToolbox are. Included where a program is made of it; the first time makes it.
# The test directory includes this after the launcher has defined iigs_guest.
if (TARGET iigs_guest AND CMAKE_CURRENT_SOURCE_DIR STREQUAL "${CMAKE_SOURCE_DIR}/tests/src")
	add_darling_executable(iigs_edit_i386 ARCHS i386 SOURCES
		"${CMAKE_SOURCE_DIR}/tests/iigs/check_edit.c" $<TARGET_OBJECTS:iigs_guest>)
	target_include_directories(iigs_edit_i386 PRIVATE "${CMAKE_CURRENT_LIST_DIR}")
	target_link_libraries(iigs_edit_i386 cxx CoreServices Carbon CoreMIDI objc)
	target_link_options(iigs_edit_i386 PRIVATE -Wl,-sdk_version,10.5)
	foreach (width IN ITEMS 320 640)
		add_test(NAME iigs_edit_${width}_i386 COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:iigs_edit_i386> ${width})
		set_tests_properties(iigs_edit_${width}_i386 PROPERTIES TIMEOUT 240)
	endforeach()
	add_darling_executable(iigs_lists_i386 ARCHS i386 SOURCES
		"${CMAKE_SOURCE_DIR}/tests/iigs/check_lists.c" $<TARGET_OBJECTS:iigs_guest>)
	target_include_directories(iigs_lists_i386 PRIVATE "${CMAKE_CURRENT_LIST_DIR}")
	target_link_libraries(iigs_lists_i386 cxx CoreServices Carbon CoreMIDI objc)
	target_link_options(iigs_lists_i386 PRIVATE -Wl,-sdk_version,10.5)
	foreach (width IN ITEMS 320 640)
		add_test(NAME iigs_lists_${width}_i386 COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:iigs_lists_i386> ${width})
		set_tests_properties(iigs_lists_${width}_i386 PROPERTIES TIMEOUT 240)
	endforeach()
endif()
if (TARGET iigs_guest)
	return()
endif()
get_filename_component(iigs_moira ${CMAKE_CURRENT_LIST_DIR}/../../../external/moira/Moira ABSOLUTE)
get_filename_component(iigs_m68k ${CMAKE_CURRENT_LIST_DIR}/../../../startup/mldr/emu/m68k ABSOLUTE)
if (NOT "i386" IN_LIST DARLING_ARCHS)
	message(STATUS "The Apple IIgs support is not built for the guest: DARLING_ARCHS has no i386")
	return()
endif()
if (NOT EXISTS ${iigs_moira}/Moira.h)
	message(STATUS "The Apple IIgs support is not built for the guest: src/external/moira is not checked out")
	return()
endif()

add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/iigs/iigs_calls.inc
	COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/iigs
	COMMAND python3 ${CMAKE_CURRENT_LIST_DIR}/iigs_calls.py ${CMAKE_CURRENT_LIST_DIR}/iigs_calls.tsv ${CMAKE_CURRENT_BINARY_DIR}/iigs/iigs_calls.inc
	DEPENDS ${CMAKE_CURRENT_LIST_DIR}/iigs_calls.py ${CMAKE_CURRENT_LIST_DIR}/iigs_calls.tsv
	VERBATIM)
set(iigs_sources iigs_cpu.c iigs_machine.c iigs_hardware.c iigs_doc.c iigs_text_screen.c
	iigs_guest.c iigs_memory_manager.c iigs_omf.c iigs_dispatch.c iigs_memory_tools.c iigs_file_type.c
	iigs_misc_tools.c iigs_tool_locator.c iigs_text_tools.c iigs_loader_tools.c iigs_resource.c iigs_tool_start.c iigs_desk.c iigs_scheduler.c iigs_adb.c
	iigs_firmware.c iigs_firmware_input.c iigs_firmware_screen.c iigs_scan.c iigs_audio.c iigs_sequencer.c iigs_midi.c iigs_sound.c iigs_notes.c iigs_sound_output.c iigs_midi_port.c iigs_speech.c iigs_speech_tools.c
	iigs_os.c iigs_os_control.c iigs_os_device.c iigs_os_files.c
	iigs_os_host.c iigs_os_metadata.c iigs_os_open.c iigs_os_path.c
	iigs_end.c iigs_clock.c iigs_stick.c iigs_pad.c
	iigs_math.c iigs_sane.c iigs_sane_packages.cpp iigs_arithmetic.c
	iigs_grafport.c iigs_quickdraw.c iigs_screen.c iigs_text.c iigs_managers.c iigs_fonts.c iigs_auxiliary.c
	iigs_events.c iigs_windows.c iigs_task_master.c iigs_lineedit.c iigs_edit.c iigs_edit_text.c iigs_edit_data.c iigs_controls.c iigs_control_tracking.c iigs_control_events.c
	iigs_control_pop_up.c iigs_lists.c iigs_list_core.c iigs_control_data.c iigs_icon_button.c iigs_menus.c iigs_menu_bar.c iigs_dialogs.c iigs_alert_window.c iigs_scrap.c iigs_standard_file.c iigs_others.c)
list(TRANSFORM iigs_sources PREPEND ${CMAKE_CURRENT_LIST_DIR}/)
# SANE is that of the 68k emulation.
set(iigs_sane_sources ${iigs_m68k}/emu_m68k_sane.cpp ${iigs_m68k}/emu_m68k_sane_dec.cpp ${iigs_m68k}/emu_m68k_sane_elems.cpp
	${iigs_moira}/FPU/FpuEnv.cpp ${iigs_moira}/FPU/FpuEnvMath.cpp ${iigs_moira}/FPU/FpuFormats.cpp ${iigs_moira}/FPU/MFloat80.cpp)
add_darling_object_library(iigs_guest ARCHS i386 SOURCES ${iigs_sources} ${iigs_sane_sources} ${CMAKE_CURRENT_BINARY_DIR}/iigs/iigs_calls.inc)
target_include_directories(iigs_guest PRIVATE ${CMAKE_CURRENT_LIST_DIR} ${CMAKE_CURRENT_BINARY_DIR}/iigs ${iigs_m68k} ${iigs_moira}
	${iigs_moira}/.. ${CMAKE_CURRENT_LIST_DIR}/../../CoreServices/src/CarbonCore)
set_target_properties(iigs_guest PROPERTIES C_STANDARD 11 CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
# It uses 128-bit integers, which clang has for i386 on request only. It expands them in place, without calls of a library.
set_source_files_properties(${iigs_sane_sources} PROPERTIES COMPILE_OPTIONS "-w;-fforce-enable-int128")
set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/iigs_text.c ${CMAKE_CURRENT_LIST_DIR}/iigs_fonts.c PROPERTIES COMPILE_OPTIONS "-fpascal-strings")

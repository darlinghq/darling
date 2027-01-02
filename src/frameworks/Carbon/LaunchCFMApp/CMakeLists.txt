# SPDX-License-Identifier: GPL-3.0-only
# LaunchCFMApp, the helper that runs a PEF or classic 68k application: a thin ppc Mach-O program (cmake/darling_ppc.cmake),
# not a slice of a fat file, so it is built and installed as it is. It is linked with libSystem, which it uses for mmap,
# dlopen and dlsym, and with the start file of programs that dyld runs. The PEF core is the sources beside this file, the
# container is src/libpef, and the classic 68k back end is src/frameworks/Carbon/Classic. The host tests of the same
# sources are in src/libpef/tests (cfm_core) and src/frameworks/Carbon/Classic (classic_launch).
#
# The libraries a PEF program imports are found through the table of cfm_libmap.c; LaunchCFMApp itself links only libSystem.
# It finds CarbonCore's loader hook at run time (launchcfmapp.c) and registers the connection table of cfm_fragments.c there.
if (NOT DARLING_PPC)
	return()
endif ()

set(libpef_dir ${CMAKE_SOURCE_DIR}/src/libpef)
set(classic_dir ${CMAKE_CURRENT_SOURCE_DIR}/../Classic)
set(classic_defs ${CMAKE_SOURCE_DIR}/src/external/multiversal/defs)
set(classic_sources cfm_classic_stub.c cfm_classic_lowmem_stub.c cfm_classic_trapcall_stub.c cfm_trap_export_stub.c cfm_records_stub.c cfm_classic_files_stub.c)
set(classic_includes ${classic_dir})
set(classic_depends "")

if (EXISTS ${classic_defs})
	find_package(Python3 QUIET COMPONENTS Interpreter)
	if (Python3_Interpreter_FOUND)
		execute_process(COMMAND ${Python3_EXECUTABLE} -I -c "import yaml" RESULT_VARIABLE _no_yaml OUTPUT_QUIET ERROR_QUIET)
		if (NOT _no_yaml)
			set(classic_gen_dir ${CMAKE_CURRENT_BINARY_DIR}/classic-gen)
			set(classic_gen_headers ${classic_gen_dir}/classic_traps.h ${classic_gen_dir}/classic_lowmem.h
				${classic_gen_dir}/classic_layouts.h ${classic_gen_dir}/classic_procinfo.h)
			file(GLOB _classic_defs_files ${classic_defs}/*.yaml)
			# the Darling headers the check of the glue compiles against (the list of ../Classic/CMakeLists.txt)
			set(classic_check_header_args "")
			foreach (h CarbonCore/MacMemory.h CarbonCore/Resources.h CarbonCore/Files.h CarbonSound/Sound.h HIToolbox/Events.h HIToolbox/Appearance.h HIToolbox/HITheme.h QD/QD.h
					classic_gestalt.h classic_mem.h classic_events.h classic_grafport.h CarbonCore/ToolUtils.h CarbonCore/FixMath.h
					CarbonCore/TextUtils.h HIServices/Icons.h HIServices/Processes.h HIToolbox/Menus.h HIToolbox/MacWindows.h HIToolbox/TextEdit.h HIToolbox/Dialogs.h HIToolbox/Controls.h HIToolbox/Help.h classic_init.h classic_menus.h classic_scrap.h classic_qdprocs.h classic_stdfile.h classic_print.h classic_files.h classic_adb.h classic_vbl.h classic_sound.h classic_windows.h classic_lists.h classic_pack6.h classic_diskinit.h classic_nav.h CarbonCore/StringCompare.h QuickTime/QuickTime.h AE/AE.h CarbonCore/Aliases.h CarbonCore/Folders.h HIToolbox/Drag.h HIToolbox/Lists.h CommonPanels/ColorPicker.h classic_time.h classic_tmgr.h classic_notify.h HIToolbox/Notification.h classic_procs.h classic_components.h)
				list(APPEND classic_check_header_args --check-header ${h})
			endforeach ()
			# The glue of the traps a Darling function serves is compiled into LaunchCFMApp, late bound: the Darling functions it calls are
			# found by name when a trap first needs one (cfm_native_m68k.c), as LaunchCFMApp links no framework.
			set(classic_import_defs ${CMAKE_SOURCE_DIR}/tools/classic-gen/appearance-101.yaml ${CMAKE_SOURCE_DIR}/tools/classic-gen/navigation-10.yaml)
			set(classic_extra_defs ${CMAKE_SOURCE_DIR}/tools/classic-gen/classic-lowmem.yaml)
			set(classic_components_defs ${CMAKE_SOURCE_DIR}/tools/classic-gen/components-extra.yaml)
			set(classic_appearance_defs ${CMAKE_SOURCE_DIR}/tools/classic-gen/appearance-dispatch.yaml)
			# The Movie Toolbox calls that Multiversal lacks.
			set(classic_quicktime_defs ${CMAKE_SOURCE_DIR}/tools/classic-gen/quicktime-extra.yaml)
			add_custom_command(OUTPUT ${classic_gen_headers} ${classic_gen_dir}/GUESS.tsv ${classic_gen_dir}/classic_glue_gen.c
					${classic_gen_dir}/classic_glue_check.c ${classic_gen_dir}/classic_appearance_imports.h ${classic_gen_dir}/classic_navigation_imports.h
				COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_SOURCE_DIR}/tools/classic-gen/gen.py --defs ${classic_defs} --extra-defs ${classic_extra_defs} --extra-defs ${classic_components_defs} --extra-defs ${CMAKE_SOURCE_DIR}/tools/classic-gen/device-manager-extra.yaml --extra-defs ${CMAKE_SOURCE_DIR}/tools/classic-gen/sound-extra.yaml --extra-defs ${classic_appearance_defs} --extra-defs ${classic_quicktime_defs} --defs ${CMAKE_SOURCE_DIR}/tools/classic-gen/appearance-101.yaml --defs ${CMAKE_SOURCE_DIR}/tools/classic-gen/navigation-10.yaml
					--out ${classic_gen_dir} --mapping ${classic_dir}/trap-status.tsv
					--glue ${classic_gen_dir}/classic_glue_gen.c --late-bind --check ${classic_gen_dir}/classic_glue_check.c
					${classic_check_header_args}
				DEPENDS ${CMAKE_SOURCE_DIR}/tools/classic-gen/gen.py ${CMAKE_SOURCE_DIR}/tools/classic-gen/layout.py
					${CMAKE_SOURCE_DIR}/tools/classic-gen/glue.py ${classic_dir}/trap-status.tsv ${_classic_defs_files} ${classic_extra_defs} ${classic_components_defs} ${classic_appearance_defs} ${classic_quicktime_defs} ${CMAKE_SOURCE_DIR}/tools/classic-gen/sound-extra.yaml ${classic_import_defs}
				COMMENT "classic-gen: trap and low-memory tables for LaunchCFMApp"
				VERBATIM)
			set(classic_sources
				${classic_dir}/classic_launch.c ${classic_dir}/classic_carbon_host.c ${classic_dir}/classic_mouse.c ${classic_dir}/classic_screen.c
				${classic_dir}/classic_image.c ${classic_dir}/classic_lowmem.c ${classic_dir}/classic_traps.c
				${classic_dir}/classic_kind.c ${classic_dir}/classic_cfm68k.c ${classic_dir}/classic_cfm68k_load.c ${classic_dir}/classic_cfm.c ${classic_dir}/classic_world.c ${classic_dir}/classic_lm.c
				${classic_dir}/classic_segload.c ${classic_dir}/classic_gestalt.c
				${classic_dir}/classic_blocks.c ${classic_dir}/classic_zone.c ${classic_dir}/classic_reshandle.c ${classic_dir}/classic_rfork.c
				${classic_dir}/classic_addressing.c ${classic_dir}/classic_mem.c ${classic_dir}/classic_ppcmem.c ${classic_dir}/classic_mirror.c
				${classic_dir}/classic_grafport.c ${classic_dir}/classic_grafport_traps.c ${classic_dir}/classic_grafport_sync.c ${classic_dir}/classic_qdprocs.c
				${classic_dir}/classic_menus.c ${classic_dir}/classic_menus_record.c ${classic_dir}/classic_scrap.c ${classic_dir}/classic_stdfile.c ${classic_dir}/classic_nav.c ${classic_dir}/classic_print.c ${classic_dir}/classic_files.c ${CMAKE_CURRENT_SOURCE_DIR}/cfm_classic_files.c ${classic_dir}/classic_video.c ${classic_dir}/classic_pack6.c ${classic_dir}/classic_diskinit.c ${classic_dir}/classic_components.c
				${classic_dir}/classic_trapcall.c ${CMAKE_CURRENT_SOURCE_DIR}/cfm_trap_export.c ${CMAKE_CURRENT_SOURCE_DIR}/cfm_records.c ${CMAKE_CURRENT_SOURCE_DIR}/cfm_records_entry.s ${classic_dir}/classic_glue.c ${classic_dir}/classic_callback.c ${classic_dir}/classic_events.c ${classic_dir}/classic_time.c
				${classic_dir}/classic_adb.c ${classic_dir}/classic_vbl.c ${classic_dir}/classic_callable.c ${classic_dir}/classic_dcmp.c ${classic_dir}/classic_tmgr.c ${classic_dir}/classic_notify.c ${classic_dir}/classic_sound.c ${classic_dir}/classic_sounddrv.c ${classic_dir}/classic_driver.c ${classic_dir}/classic_floppy.c ${classic_dir}/classic_run.c ${classic_dir}/classic_mm.c ${classic_dir}/classic_trace.c ${classic_dir}/classic_windows.c ${classic_dir}/classic_dialogs.c ${classic_dir}/classic_idle_trace.c ${classic_dir}/classic_lists.c ${classic_dir}/classic_procs.c ${classic_dir}/classic_controls.c ${classic_dir}/classic_fstables.c ${classic_dir}/classic_init.c ${classic_dir}/classic_qd_carbon.c ${classic_dir}/classic_trapaddr.c ${classic_dir}/classic_strings.c ${classic_dir}/classic_fixconv.c ${classic_dir}/classic_toolutil.c
				${classic_gen_dir}/classic_glue_gen.c)
			list(APPEND classic_includes ${classic_gen_dir})
			set(classic_depends ${classic_gen_headers} ${classic_gen_dir}/classic_glue_gen.c ${classic_gen_dir}/classic_glue_check.c
				${classic_gen_dir}/classic_appearance_imports.h ${classic_gen_dir}/classic_navigation_imports.h)
		endif ()
	endif ()
endif ()

# For the tests only: the Memory Manager checks every trap's handling of the master pointers against going through all of them,
# and aborts on a difference (classic_zone.c). Off in a product build.
option(CLASSIC_ZONE_CHECK "Check the classic Memory Manager's master pointer handling (for tests; slow)" OFF)
set(classic_zone_check "")
if (CLASSIC_ZONE_CHECK)
	set(classic_zone_check -DCLASSIC_ZONE_CHECK)
endif ()

darling_ppc_executable(LaunchCFMApp
	SOURCES
		launchcfmapp.c cfm_applibs.c cfm_quit_alert.c cfm_appheap.c cfm_main.c cfm_app_files.c cfm_file.c cfm_unpack.c cfm_initblock.c cfm_host_posix.c cfm_launch.c cfm_layout.c cfm_resolve.c cfm_libmap.c
		cfm_status.c cfm_run.c cfm_resfork.c cfm_resource.c cfm_qd.c cfm_bridge.c cfm_gate.c cfm_native.c cfm_gestalt.c cfm_vectors.c cfm_stdclib.c cfm_upp.c cfm_callable.c cfm_codepool.c
		cfm_mixedmode.c cfm_adapt.c cfm_toolbox.c cfm_fragments.c cfm_fragments_carbon.c cfm_call.s
		cfm_trace.c cfm_trace_entry.s
		cfm_m68k.c cfm_m68k_marshal.c cfm_m68k_dyn.c cfm_mm68k.c cfm_native_m68k.c
		${classic_sources} cfm_classic_calls.c cfm_c_forms.c ${classic_dir}/classic_toolbox.c cfm_classic_absent.c cfm_lm.c
		cfm_pkg1.c cfm_pkg2.c cfm_pkg3.c cfm_pkg4.c cfm_pkg5.c cfm_pkg6.c cfm_pkg7.c
		${libpef_dir}/pef.c ${libpef_dir}/pef_pidata.c ${libpef_dir}/pef_loader.c ${libpef_dir}/pef_reloc.c
		${libpef_dir}/pef_prepare.c ${libpef_dir}/pef_exports.c
	DEFINITIONS -DCLASSIC_LATE_BIND -DCLASSIC_RUN_LOOP ${classic_zone_check}
	COMPILE_DEPENDS ${classic_depends}
	INCLUDE_DIRECTORIES ${libpef_dir}/include ${libpef_dir} ${CMAKE_CURRENT_SOURCE_DIR}
		${CMAKE_SOURCE_DIR}/src/startup/mldr/emu/m68k
		${CMAKE_SOURCE_DIR}/src/external/darling-dmg/include
		${CMAKE_SOURCE_DIR}/src/frameworks/CoreServices/src/CarbonCore ${classic_includes}
	# an argument of the wrong structure type is an error here; the options of the other ppc slices let it pass without a word
	COMPILE_OPTIONS -Werror=incompatible-pointer-types
	# The image lies at 16 MiB, above the low memory that it gives the program as RAM (cfm_posix_reserve_low); -pie lets
	# mldr load it elsewhere if that address is taken
	LINK_OPTIONS -pie -image_base 0x01000000
	START_FILE crt1.10.5
	LIBRARIES system)

# The check of the glue against Darling's own headers (tools/classic-gen --check): _Static_asserts on the offsets of the parameter block
# fields the glue translates and on the size and signedness of every argument and result of the Darling functions it calls. It
# compiles only if Darling's declarations are what the glue assumes, so a change to a header or to the trap list that breaks the
# glue breaks the build. Nothing is linked from it.
if (classic_depends)
	darling_ppc_object_file(classic_glue_check
		SOURCES ${classic_gen_dir}/classic_glue_check.c
		OUTPUT_NAME classic_glue_check.o
		INCLUDE_DIRECTORIES ${classic_includes} ${CMAKE_SOURCE_DIR}/src/frameworks/CoreServices/src/CarbonCore)
endif ()

# The same for the sizes and offsets classic_nav.h holds of Navigation Services' records (Darling's are larger than the 68k ones).
if (classic_depends)
	darling_ppc_object_file(classic_nav_check
		SOURCES ${classic_dir}/classic_nav_check.c
		OUTPUT_NAME classic_nav_check.o
		INCLUDE_DIRECTORIES ${classic_includes} ${CMAKE_CURRENT_SOURCE_DIR}/../NavigationServices/include)
endif ()

# And for the layout of Darling's BitMap, PixMap and GDevice that classic_qd_native.h holds (the 32-bit half of the check: the host's half is the test
# test_classic_qd_native, which builds the same file for a 64-bit host).
darling_ppc_object_file(classic_qd_native_check
	SOURCES ${classic_dir}/classic_qd_native_check.c
	OUTPUT_NAME classic_qd_native_check.o
	INCLUDE_DIRECTORIES ${classic_includes} ${CMAKE_CURRENT_SOURCE_DIR}/../../ApplicationServices/QD/include)

# darling_ppc_executable() makes a target that is not part of all
add_custom_target(LaunchCFMApp_build ALL)
add_dependencies(LaunchCFMApp_build LaunchCFMApp_ppc)

install(PROGRAMS "$<TARGET_PROPERTY:LaunchCFMApp_ppc,PPC_FILE>"
	DESTINATION libexec/darling/System/Library/Frameworks/Carbon.framework/Versions/A/Support)

# SPDX-License-Identifier: GPL-3.0-only
# LaunchCFMApp, the helper that runs a PEF application: a thin ppc Mach-O program (cmake/darling_ppc.cmake), not a slice
# of a fat file, so it is built and installed as it is. It is linked with libSystem, which it uses for mmap, dlopen and dlsym,
# and with the start file of programs that dyld runs. The core is the sources beside this file, the container is
# src/libpef. The host tests of the same sources are in src/libpef/tests (cfm_core).
#
# The libraries a PEF program imports are found through the table of cfm_libmap.c; LaunchCFMApp itself links only libSystem.
# It finds CarbonCore's loader hook at run time (launchcfmapp.c) and registers the connection table of cfm_fragments.c there.
if (NOT DARLING_PPC)
	return()
endif ()

set(libpef_dir ${CMAKE_SOURCE_DIR}/src/libpef)

darling_ppc_executable(LaunchCFMApp
	SOURCES
		launchcfmapp.c cfm_main.c cfm_file.c cfm_initblock.c cfm_host_posix.c cfm_launch.c cfm_layout.c cfm_resolve.c cfm_libmap.c
		cfm_status.c cfm_run.c cfm_resfork.c cfm_resource.c cfm_qd.c cfm_bridge.c cfm_gate.c cfm_native.c cfm_stdclib.c cfm_upp.c cfm_codepool.c
		cfm_mixedmode.c cfm_adapt.c cfm_fragments.c cfm_fragments_carbon.c cfm_call.s
		${libpef_dir}/pef.c ${libpef_dir}/pef_pidata.c ${libpef_dir}/pef_loader.c ${libpef_dir}/pef_reloc.c
		${libpef_dir}/pef_prepare.c ${libpef_dir}/pef_exports.c
	INCLUDE_DIRECTORIES ${libpef_dir}/include ${libpef_dir} ${CMAKE_CURRENT_SOURCE_DIR}
		${CMAKE_SOURCE_DIR}/src/frameworks/CoreServices/src/CarbonCore
	# -pie lets mldr slide LaunchCFMApp above Linux vm.mmap_min_addr and 16 KiB host pages
	LINK_OPTIONS -pie
	START_FILE crt1.10.5
	LIBRARIES system)

# darling_ppc_executable() makes a target that is not part of all
add_custom_target(LaunchCFMApp_build ALL)
add_dependencies(LaunchCFMApp_build LaunchCFMApp_ppc)

install(PROGRAMS "$<TARGET_PROPERTY:LaunchCFMApp_ppc,PPC_FILE>"
	DESTINATION libexec/darling/System/Library/Frameworks/Carbon.framework/Versions/A/Support)

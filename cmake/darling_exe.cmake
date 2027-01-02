if(COMMAND cmake_policy)
	cmake_policy(SET CMP0003 NEW)
	cmake_policy(SET CMP0011 NEW)
endif(COMMAND cmake_policy)

include(use_ld64)
include(architecture)

# darling_executable_archs(<out-var>): the slices executables are built for: the enabled 64-bit ones. Only a
# build of some slices of Darling (DARLING_SKIP_EMPTY_SLICES, the per-slice CI) can have none, and builds
# the enabled 32-bit one then; the staging of the CI drops those executables, except the ones listed in
# fat-executables.txt: the fat ones, and those whose ARCHS name the 32-bit slice. Objects an executable
# links (an object library, say) must be built for these slices.
function(darling_executable_archs out)
	if (DARLING_ARCHS_64BIT OR NOT DARLING_SKIP_EMPTY_SLICES)
		set(${out} ${DARLING_ARCHS_64BIT} PARENT_SCOPE)
	else ()
		set(${out} ${DARLING_ARCHS_32BIT} PARENT_SCOPE)
	endif ()
endfunction()

# add_darling_executable(<name> <sources>...)
# add_darling_executable(<name> ARCHS <arch>... SOURCES <sources>...)
#
# An executable for the enabled 64-bit slices (x86_64 and/or arm64), as a fat file when there are
# several. Programs are 64-bit only; the exceptions are explicit: ARCHS names the slices (those of
# them that are enabled), for a program of one slice such as a Movie Toolbox test for i386 only, and
# make_fat() on the target gives it every slice.
FUNCTION(add_darling_executable exe)
	cmake_parse_arguments(EXE "" "" "ARCHS;SOURCES" ${ARGN})
	foreach(f IN LISTS EXE_UNPARSED_ARGUMENTS EXE_SOURCES)
		set(files ${files} ${f})
	endforeach(f)

	if ("ARCHS" IN_LIST ARGN)
		darling_archs(exe_archs ARCHS ${EXE_ARCHS})
		# A 32-bit program that was asked for: the staging of the CI keeps it.
		if (DARLING_ARCHS_32BIT AND DARLING_ARCHS_32BIT IN_LIST exe_archs)
			darling_note_fat_targets(${exe})
		endif ()
	else ()
		darling_executable_archs(exe_archs)
	endif ()
	if (NOT exe_archs)
		message(FATAL_ERROR "add_darling_executable(${exe}): none of the requested slices is enabled (DARLING_ARCHS: ${DARLING_ARCHS})")
	endif ()

	add_executable(${exe} ${files})
	set_property(TARGET ${exe} APPEND_STRING PROPERTY
		LINK_FLAGS " ${CMAKE_EXE_LINKER_FLAGS} -nostdlib \"${CMAKE_BINARY_DIR}/src/external/csu/CMakeFiles/crt1.10.6.dir/start.S.o\" ")

	foreach (arch IN LISTS exe_archs)
		target_compile_options(${exe} PRIVATE "SHELL:-arch ${arch}")
	endforeach ()
	darling_arch_flags(exe_arch_flags ${exe_archs})
	set_property(TARGET ${exe} APPEND_STRING PROPERTY LINK_FLAGS " ${exe_arch_flags}")
	list(LENGTH exe_archs exe_arch_count)
	if (exe_arch_count GREATER 1)
		# The driver joins the slices with lipo
		target_compile_options(${exe} PRIVATE "SHELL:-B \"${CMAKE_BINARY_DIR}/src/external/cctools-port/cctools/misc/\"")
		add_dependencies(${exe} lipo)
	endif ()

	use_ld64(${exe})
	target_link_libraries(${exe} system)
	add_dependencies(${exe} crt1.10.6)

	if ((NOT NO_DSYM) AND (NOT ${exe}_NO_DSYM))
		dsym(${exe})
	endif ((NOT NO_DSYM) AND (NOT ${exe}_NO_DSYM))
ENDFUNCTION(add_darling_executable)


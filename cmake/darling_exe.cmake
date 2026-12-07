if(COMMAND cmake_policy)
	cmake_policy(SET CMP0003 NEW)
	cmake_policy(SET CMP0011 NEW)
endif(COMMAND cmake_policy)

include(use_ld64)
include(architecture)
include(darling_lib)

# darling_executable_archs(<out-var>): the slices executables are built for: the enabled 64-bit ones. The
# list is empty in a build of the 32-bit slice alone. Objects an executable links (an object library,
# say) must be built for these slices.
function(darling_executable_archs out)
	set(${out} ${DARLING_ARCHS_64BIT} PARENT_SCOPE)
endfunction()

# add_darling_executable(<name> <sources>...)
# add_darling_executable(<name> ARCHS <arch>... SOURCES <sources>...)
#
# An executable for the enabled 64-bit slices (x86_64 and/or arm64), as a fat file when there are
# several. Programs are 64-bit only. The exceptions are explicit: ARCHS names the slices (those of
# them that are enabled), for a program of one slice, a Movie Toolbox test for i386 only; and
# make_fat() on the target, for a program that has to have every slice.
#
# When no slice is enabled for the program (a 64-bit program in a DARLING_ARCHS=i386 build) that is a
# configure error, or with DARLING_SKIP_EMPTY_SLICES the program is skipped: the target still
# exists, so that what follows it in the CMakeLists.txt works, but it has the property
# DARLING_NO_SLICE, is left out of "all" and of install(TARGETS), and is configured for the enabled
# 32-bit slice only to be built when something asks for it or make_fat() is called on it.
FUNCTION(add_darling_executable exe)
	cmake_parse_arguments(EXE "" "" "ARCHS;SOURCES" ${ARGN})
	foreach(f IN LISTS EXE_UNPARSED_ARGUMENTS EXE_SOURCES)
		set(files ${files} ${f})
	endforeach(f)

	if ("ARCHS" IN_LIST ARGN)
		darling_archs(exe_archs ARCHS ${EXE_ARCHS})
	else ()
		darling_executable_archs(exe_archs)
	endif ()
	set(skipped FALSE)
	if (NOT exe_archs)
		darling_skip_empty_slices(skipped "add_darling_executable(${exe})")
		if (NOT DARLING_ARCHS_32BIT)
			darling_make_skipped_target(${exe})
			return()
		endif ()
		set(exe_archs ${DARLING_ARCHS_32BIT})
	endif ()

	add_executable(${exe} ${files})
	set_property(TARGET ${exe} APPEND_STRING PROPERTY
		LINK_FLAGS " ${CMAKE_EXE_LINKER_FLAGS} -nostdlib ${CMAKE_BINARY_DIR}/src/external/csu/CMakeFiles/crt1.10.6.dir/start.S.o ")

	foreach (arch IN LISTS exe_archs)
		target_compile_options(${exe} PRIVATE "SHELL:-arch ${arch}")
	endforeach ()
	darling_arch_flags(exe_arch_flags ${exe_archs})
	set_property(TARGET ${exe} APPEND_STRING PROPERTY LINK_FLAGS " ${exe_arch_flags}")
	list(LENGTH exe_archs exe_arch_count)
	if (exe_arch_count GREATER 1)
		# The driver joins the slices with lipo
		target_compile_options(${exe} PRIVATE "SHELL:-B ${CMAKE_BINARY_DIR}/src/external/cctools-port/cctools/misc/")
		add_dependencies(${exe} lipo)
		_darling_fat_header_dependencies(${exe})
	endif ()
	if (skipped)
		set_target_properties(${exe} PROPERTIES EXCLUDE_FROM_ALL TRUE DARLING_NO_SLICE TRUE)
	endif ()

	use_ld64(${exe})
	target_link_libraries(${exe} system)
	add_dependencies(${exe} crt1.10.6)

	if ((NOT NO_DSYM) AND (NOT ${exe}_NO_DSYM))
		dsym(${exe})
	endif ((NOT NO_DSYM) AND (NOT ${exe}_NO_DSYM))
ENDFUNCTION(add_darling_executable)


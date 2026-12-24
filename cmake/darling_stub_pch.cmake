# A precompiled Foundation header for the generated stub classes of the frameworks.
#
# Thousands of sources in frameworks/ and private-frameworks/ hold a placeholder class that does nothing
# but forward messages, and compiling one is mostly parsing the Foundation headers that its own header
# includes. Those sources, and only those, are compiled with Foundation precompiled.
#
# The precompiled headers are kept in a directory (stub-pch/Foundation.h.gch) with one file for each
# slice, with and without ARC. A compile reads "-include stub-pch/Foundation.h" and clang picks the file
# that matches each -arch, which also works for the fat objects that clang builds with several of them.

set(DARLING_STUB_PCH_DIR "${CMAKE_BINARY_DIR}/stub-pch")
set(DARLING_STUB_PCH_HEADER "${DARLING_STUB_PCH_DIR}/Foundation.h")

option(DARLING_STUB_PCH "Precompile the Foundation headers for the generated stub classes" ON)

# darling_add_stub_pch(): defines the precompiled headers. Call it where the compiler flags and include
# directories are those of the frameworks, before add_framework() is used.
function(darling_add_stub_pch)
	if (NOT DARLING_STUB_PCH OR NOT CMAKE_C_COMPILER_ID MATCHES "Clang" OR CMAKE_VERSION VERSION_LESS 3.19)
		return()
	endif ()

	file(CONFIGURE OUTPUT "${DARLING_STUB_PCH_HEADER}" CONTENT "#import <Foundation/Foundation.h>\n")
	file(CONFIGURE OUTPUT "${DARLING_STUB_PCH_DIR}/Foundation.m" CONTENT "#include \"Foundation.h\"\n")

	get_directory_property(definitions COMPILE_DEFINITIONS)
	get_directory_property(options COMPILE_OPTIONS)
	set_property(GLOBAL PROPERTY _DARLING_STUB_PCH_DEFINITIONS "${definitions}")
	set_property(GLOBAL PROPERTY _DARLING_STUB_PCH_OPTIONS "${options}")
	set_property(GLOBAL PROPERTY _DARLING_STUB_PCH_FLAGS "${CMAKE_C_FLAGS}")

	# ccache does not cache a compile that uses a precompiled header unless it is told that
	# it may, so the targets with one add that to what is configured.
	get_property(launcher GLOBAL PROPERTY RULE_LAUNCH_COMPILE)
	if (launcher MATCHES "ccache")
		execute_process(COMMAND ${CCACHE_PROGRAM} --get-config sloppiness
			OUTPUT_VARIABLE sloppiness OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
		string(REPLACE " " "" sloppiness "${sloppiness}")
		string(REPLACE "," ";" sloppiness "${sloppiness}")
		list(APPEND sloppiness pch_defines time_macros)
		list(REMOVE_DUPLICATES sloppiness)
		string(REPLACE ";" "," sloppiness "${sloppiness}")
		set_property(GLOBAL PROPERTY _DARLING_STUB_PCH_LAUNCHER
			"env CCACHE_SLOPPINESS=${sloppiness} \"${CCACHE_PROGRAM}\"")
	endif ()

	set(pch_files "")
	foreach (arch IN LISTS DARLING_ARCHS)
		foreach (memory mrc arc)
			set(lib darling_stub_pch_${arch}_${memory})
			add_library(${lib} OBJECT EXCLUDE_FROM_ALL "${DARLING_STUB_PCH_DIR}/Foundation.m")
			target_compile_options(${lib} PRIVATE "SHELL:-arch ${arch}" -x objective-c-header)
			if (memory STREQUAL "arc")
				target_compile_options(${lib} PRIVATE -fobjc-arc)
			endif ()
			# A precompiled header records the files it was made from, so one that ccache
			# restored from another build directory would not be usable.
			set_target_properties(${lib} PROPERTIES RULE_LAUNCH_COMPILE "" POSITION_INDEPENDENT_CODE ON)

			set(pch "${DARLING_STUB_PCH_HEADER}.gch/${arch}-${memory}")
			add_custom_command(OUTPUT "${pch}"
				COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_OBJECTS:${lib}> "${pch}"
				DEPENDS ${lib} $<TARGET_OBJECTS:${lib}>
				VERBATIM)
			list(APPEND pch_files "${pch}")
		endforeach ()
	endforeach ()

	add_custom_target(darling_stub_pch DEPENDS ${pch_files})
endfunction()

# darling_use_stub_pch(<target> <source>...): compiles the stub classes among the sources of the target
# with the precompiled header. Call it in the directory of the target. The work is deferred to the end of
# that directory, when all the options of the target are known.
function(darling_use_stub_pch target)
	if (NOT TARGET darling_stub_pch)
		return()
	endif ()
	cmake_language(EVAL CODE "cmake_language(DEFER CALL _darling_apply_stub_pch [[${target}]] [[${ARGN}]])")
endfunction()

# clang takes a precompiled header out of a directory only if the compile has the same language options
# and no macros that the header was not made with. A target or directory that adds any gets no
# precompiled header. ARC is the exception, there is a header for it.
function(_darling_stub_pch_suits target result)
	set(${result} FALSE PARENT_SCOPE)

	get_property(base_definitions GLOBAL PROPERTY _DARLING_STUB_PCH_DEFINITIONS)
	get_property(base_options GLOBAL PROPERTY _DARLING_STUB_PCH_OPTIONS)
	get_property(base_flags GLOBAL PROPERTY _DARLING_STUB_PCH_FLAGS)
	get_directory_property(definitions COMPILE_DEFINITIONS)
	get_directory_property(options COMPILE_OPTIONS)
	list(REMOVE_ITEM options -fobjc-arc)
	if (NOT "${definitions}" STREQUAL "${base_definitions}" OR NOT "${options}" STREQUAL "${base_options}"
			OR NOT "${CMAKE_C_FLAGS}" STREQUAL "${base_flags}")
		return()
	endif ()

	get_target_property(definitions ${target} COMPILE_DEFINITIONS)
	get_target_property(options ${target} COMPILE_OPTIONS)
	get_target_property(flags ${target} COMPILE_FLAGS)
	if (NOT options)
		set(options "")
	endif ()
	# The options that add_darling_object_library() and add_circular() set.
	list(FILTER options EXCLUDE REGEX "^(-fobjc-arc|SHELL:-arch |SHELL:-B )")
	list(REMOVE_ITEM options ${base_options})
	if (definitions OR options OR flags MATCHES "(^| )-(D|U|O|std=)")
		return()
	endif ()

	# A library that is linked in can add options too (icucore defines a macro for its users).
	get_target_property(pending ${target} LINK_LIBRARIES)
	set(seen "")
	while (pending)
		list(POP_FRONT pending library)
		if (NOT TARGET "${library}" OR library IN_LIST seen)
			continue()
		endif ()
		list(APPEND seen "${library}")
		get_target_property(definitions ${library} INTERFACE_COMPILE_DEFINITIONS)
		get_target_property(options ${library} INTERFACE_COMPILE_OPTIONS)
		if (definitions OR options)
			return()
		endif ()
		get_target_property(libraries ${library} INTERFACE_LINK_LIBRARIES)
		if (libraries)
			list(APPEND pending ${libraries})
		endif ()
	endwhile ()

	set(${result} TRUE PARENT_SCOPE)
endfunction()

function(_darling_apply_stub_pch target sources)
	_darling_stub_pch_suits(${target} suits)
	if (NOT suits)
		return()
	endif ()

	set(used FALSE)
	foreach (source IN LISTS sources)
		if (NOT source MATCHES "\\.m$")
			continue()
		endif ()
		get_filename_component(path "${source}" ABSOLUTE)
		if (NOT EXISTS "${path}")
			continue()
		endif ()
		# The header of such a class includes Foundation, so nothing new becomes visible to it.
		file(STRINGS "${path}" stub REGEX "DarlingStubForwardInvocation" LIMIT_COUNT 1)
		if (NOT stub)
			continue()
		endif ()
		# Not COMPILE_FLAGS: the ppc slice takes those too, and it is compiled with GCC.
		set_property(SOURCE "${path}" APPEND PROPERTY COMPILE_OPTIONS -include "${DARLING_STUB_PCH_HEADER}")
		set(used TRUE)
	endforeach ()

	if (used)
		# A macro on the command line that the header was not made with makes clang refuse it, and
		# the <target>_EXPORTS that CMake defines for a shared library is one.
		set_target_properties(${target} PROPERTIES DEFINE_SYMBOL "")
		get_property(launcher GLOBAL PROPERTY _DARLING_STUB_PCH_LAUNCHER)
		if (launcher)
			set_target_properties(${target} PROPERTIES RULE_LAUNCH_COMPILE "${launcher}")
		endif ()
		add_dependencies(${target} darling_stub_pch)
	endif ()
endfunction()

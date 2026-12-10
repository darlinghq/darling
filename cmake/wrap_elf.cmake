if(COMMAND cmake_policy)
	# cmake_policy(SET CMP0177 NEW)
endif(COMMAND cmake_policy)

include(darling_lib)
#include(CMakeParseArguments)

# wrap_elf(name elfname [destination] [OPTIONAL <availability-function>])
#
# With OPTIONAL the wrapper does not abort the process at load time when the ELF
# library is missing on the host. It exports "int <availability-function>(void)",
# which returns non-zero if the library could be loaded; callers must check it
# before using any function of the library.
function(wrap_elf name elfname)
	set(destination "usr/lib/native")
	set(availability "")
	set(extra ${ARGN})
	if (extra)
		list(GET extra 0 first)
		if (NOT first STREQUAL "OPTIONAL")
			set(destination ${first})
			list(REMOVE_AT extra 0)
		endif ()
	endif ()
	if (extra)
		list(GET extra 0 keyword)
		if (NOT keyword STREQUAL "OPTIONAL")
			message(FATAL_ERROR "wrap_elf: expected OPTIONAL <availability-function>")
		endif ()
		list(GET extra 1 availability)
	endif ()

	set(_wrap_elfname "${elfname}")
	# a library Darling builds itself, $<TARGET_FILE:target>: wrapgen runs after the target is linked
	set(_wrap_elf_depends "")
	if (_wrap_elfname MATCHES "^\\$<TARGET_FILE:([^>]+)>$")
		set(_wrap_elf_depends ${CMAKE_MATCH_1})
	elseif (NOT IS_ABSOLUTE "${_wrap_elfname}" AND NOT EXISTS "${_wrap_elfname}")
		get_filename_component(_wrap_elf_base "${_wrap_elfname}" NAME_WE)
		string(REGEX REPLACE "^lib" "" _wrap_elf_libname "${_wrap_elf_base}")
		find_library(_WRAP_ELF_${name}_PATH NAMES ${_wrap_elf_libname} ${_wrap_elf_base} ${_wrap_elfname} NAMES_PER_DIR)
		if (_WRAP_ELF_${name}_PATH)
			set(_wrap_elfname "${_WRAP_ELF_${name}_PATH}")
		endif ()
	endif ()

	add_custom_command(
		OUTPUT
			${CMAKE_CURRENT_BINARY_DIR}/${name}.c
		COMMAND
			${CMAKE_BINARY_DIR}/src/libelfloader/wrapgen/wrapgen
				${_wrap_elfname}
				${CMAKE_CURRENT_BINARY_DIR}/${name}.c
				${CMAKE_CURRENT_BINARY_DIR}/${name}_vars.h
				${availability}
		DEPENDS
			wrapgen ${_wrap_elf_depends}
	)

	set(DYLIB_INSTALL_NAME "/${destination}/lib${name}.dylib")
	include_directories(${CMAKE_SOURCE_DIR}/src/startup/mldr/elfcalls)
	add_darling_library(${name} SHARED ${CMAKE_CURRENT_BINARY_DIR}/${name}.c)
	target_link_libraries(${name} PRIVATE system)
	make_fat(${name})
	install(TARGETS ${name} DESTINATION libexec/darling/${destination})

	# The ppc slice (opt-in, see cmake/darling_ppc.cmake): the same generated wrapper, compiled for ppc. It
	# resolves the host library through the same elfcalls interface; what the host function receives and returns
	# is up to the execution layer (see the interface inventory of the ppc slice). The ppc code only loads the
	# wrapper of a library it uses, so the wrappers of the libraries of the ppc slice are enough.
	if (DARLING_PPC)
		darling_ppc_library(${name}
			SOURCES ${CMAKE_CURRENT_BINARY_DIR}/${name}.c
			# the SDK too: wrap_elf() may be called before the directory has the SDK's include directories
			# (PipeWire.cmake), which add_darling_library() gets from its compile flags
			INCLUDE_DIRECTORIES ${CMAKE_SOURCE_DIR}/src/startup/mldr/elfcalls
				${CMAKE_SOURCE_DIR}/${DARLING_SDK_RELATIVE_PATH}/usr/include
				${CMAKE_BINARY_DIR}/${DARLING_SDK_RELATIVE_PATH}/usr/include
			INSTALL_NAME "/${destination}/lib${name}.dylib"
			LIBRARIES system)
		set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/${name}.c PROPERTIES GENERATED TRUE)
		darling_ppc_merge(${name} ${name})
	endif ()
endfunction(wrap_elf)


# SPDX-License-Identifier: GPL-3.0-only
# Included by the throwaway top-level project capture.py generates, after Darling's own cmake/ modules and before the library's
# add_subdirectory: what a real configure of the library must not do on this host, and the dump that reads its targets afterwards.

# The SDK generators `file(REMOVE_RECURSE)` below DARLING_TOP_DIRECTORY (cmake/darling_open_source_sdk.cmake) and regenerate headers.
function(remove_sdk_framework)
endfunction()
function(generate_sdk_framework)
endfunction()

# The capture runs no compiler: project(<name>) and enable_language() would detect one on this host with the cfg's sentinel flags,
# and no source list depends on the result. project() keeps the variables a library reads back from it.
macro(project tp_name)
	if(NOT "${ARGN}" STREQUAL "")
		message(FATAL_ERROR "project(${tp_name} ${ARGN}) sets variables (<name>_VERSION and others) the capture does not compute")
	endif()
	set(PROJECT_NAME "${tp_name}")
	set(${tp_name}_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
	set(${tp_name}_BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}")
	set(PROJECT_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
	set(PROJECT_BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}")
endmacro()
function(enable_language)
endfunction()

# What the capture cannot repeat fails loud, unless macos.cfg allows the exact call and gives its results.
foreach(c find_package pkg_check_modules)
	cmake_language(EVAL CODE "function(${c} first)
	if(\"${c}:\${first}\" IN_LIST TP_ALLOWED)
		return()
	endif()
	message(FATAL_ERROR \"${c}(\${first}) runs code or reads the host: list it as `allow = ${c}(\${first}) : reason` in macos.cfg and set its results there\")
endfunction()")
endforeach()

# The variables defined when the library starts: a condition on one of them is not silently false.
function(tp_cmake_identity file)
	file(WRITE "${file}" "${CMAKE_VERSION}\n${CMAKE_ROOT}\n")
endfunction()

function(tp_snapshot file truthy)
	get_cmake_property(vars VARIABLES)
	set(defined "")
	set(true_vars "")
	foreach(v IN LISTS vars)
		if(NOT "${${v}}" STREQUAL "")  # an empty platform variable (no compiler runs here) is not a value a condition may rely on
			string(APPEND defined "${v}\n")
			if(${v})
				string(APPEND true_vars "${v}\n")
			endif()
		endif()
	endforeach()
	file(WRITE "${file}" "${defined}")
	file(WRITE "${truthy}" "${true_vars}")  # macos.cfg's `off` must not name one of these
endfunction()

# The sources of a target as CMake's own model has them: relative entries against the target's SOURCE_DIR (or its BINARY_DIR for a
# generated file), an object library's objects through its own sources. Any other generator expression is refused.
function(tp_add file target s)
	get_target_property(dir ${target} SOURCE_DIR)
	if(NOT IS_ABSOLUTE "${s}")
		get_target_property(bdir ${target} BINARY_DIR)
		get_property(generated SOURCE "${bdir}/${s}" DIRECTORY "${dir}" PROPERTY GENERATED)
		if(generated AND NOT EXISTS "${dir}/${s}")  # add_custom_command(OUTPUT x) names a file of the build directory
			set(dir "${bdir}")
		endif()
		set(s "${dir}/${s}")
	endif()
	file(APPEND "${file}" "${s}\n")
endfunction()

function(tp_sources target)
	if(NOT TARGET ${target})
		message(FATAL_ERROR "macos.cfg names the target ${target}, which the library did not create")
	endif()
	get_target_property(sources ${target} SOURCES)
	if(NOT sources)
		message(FATAL_ERROR "the target ${target} has no sources")
	endif()
	foreach(s IN LISTS sources)
		if(s MATCHES "^\\$<TARGET_OBJECTS:([^>]+)>$")
			set(obj ${CMAKE_MATCH_1})
			if(NOT TARGET ${obj})
				message(FATAL_ERROR "${target} takes the objects of ${obj}, which the library did not create")
			endif()
			get_target_property(obj_sources ${obj} SOURCES)
			foreach(o IN LISTS obj_sources)
				if(o MATCHES "\\$<")  # CMake does not expand an object library's own TARGET_OBJECTS, so a chain is not a flat list
					message(FATAL_ERROR "the object library ${obj} has a generator expression in its sources: ${o}")
				endif()
				tp_add("${TP_OUT}/sources.txt" ${obj} "${o}")
			endforeach()
		elseif(s MATCHES "\\$<")
			message(FATAL_ERROR "generator expression in the sources of ${target}: ${s}")
		else()
			tp_add("${TP_OUT}/sources.txt" ${target} "${s}")
		endif()
	endforeach()
endfunction()

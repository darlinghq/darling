# Units: groups of subdirectories that can be built in one CI job, stored, and restored in
# another instead of being built again.
#
#   darling_add_unit(<unit> <dir> [<binary-dir>])
#       add_subdirectory(), unless <unit> is in DARLING_PREBUILT_UNITS (imported once from
#       DARLING_UNITS_DIR/<unit>.cmake: each target comes back as an imported target or empty
#       custom target whose files are already in the build directory) or in DARLING_SKIP_UNITS
#       (skipped completely: built and installed by another job, and nothing here links against it).
#   darling_export_unit(<unit> [GLOBAL_PROPERTIES <property>...])
#       writes DARLING_UNITS_DIR/<unit>.cmake, and <unit>.targets, the ninja targets that build the
#       unit. Called for each unit in DARLING_EXPORT_UNITS, after its last darling_add_unit().
#       The global properties the unit's directories set for later directories to read are copied
#       into the description.
#
# All three lists are empty by default: every unit is then built as it always was. The source and build
# directories have to be the same in the two builds, as the imported files are at absolute paths.
# Describing a unit needs CMake 3.19 (a directory property of a build directory).
include_guard(GLOBAL)

set(DARLING_PREBUILT_UNITS "" CACHE STRING "Units to import from DARLING_UNITS_DIR instead of building them")
set(DARLING_SKIP_UNITS "" CACHE STRING "Units whose directories are skipped (built in another job)")
set(DARLING_EXPORT_UNITS "" CACHE STRING "Units to describe in DARLING_UNITS_DIR for a build that imports them")
set(DARLING_UNITS_DIR "${CMAKE_BINARY_DIR}/units" CACHE PATH "Where units are described")

macro(darling_add_unit unit dir)
	if ("${unit}" IN_LIST DARLING_PREBUILT_UNITS)
		_darling_import_unit("${unit}")
	elseif ("${unit}" IN_LIST DARLING_SKIP_UNITS)
	else ()
		add_subdirectory(${dir} ${ARGN})
		# the build directory names the directory: one source directory can be added twice (libsimple)
		get_filename_component(_darling_unit_src "${dir}" ABSOLUTE)
		set(_darling_unit_bin_arg "${ARGN}")
		if (_darling_unit_bin_arg)
			get_filename_component(_darling_unit_bin "${_darling_unit_bin_arg}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_BINARY_DIR}")
		else ()
			file(RELATIVE_PATH _darling_unit_rel "${CMAKE_CURRENT_SOURCE_DIR}" "${_darling_unit_src}")
			set(_darling_unit_bin "${CMAKE_CURRENT_BINARY_DIR}/${_darling_unit_rel}")
		endif ()
		set_property(GLOBAL APPEND PROPERTY DARLING_UNIT_DIRS_${unit} "${_darling_unit_bin}")
	endif ()
endmacro()

function(_darling_import_unit unit)
	get_property(imported GLOBAL PROPERTY DARLING_UNIT_IMPORTED_${unit})
	if (imported)
		return()
	endif ()
	set_property(GLOBAL PROPERTY DARLING_UNIT_IMPORTED_${unit} TRUE)
	if (NOT EXISTS "${DARLING_UNITS_DIR}/${unit}.cmake")
		message(FATAL_ERROR "DARLING_PREBUILT_UNITS has ${unit}, but ${DARLING_UNITS_DIR}/${unit}.cmake does not exist")
	endif ()
	message(STATUS "Importing the prebuilt unit ${unit}")
	# the commands that the unit's directories define by including these modules, which later
	# directories use without including them
	include(darling_exe)
	include(darling_framework)
	include("${DARLING_UNITS_DIR}/${unit}.cmake")
endfunction()

function(darling_export_unit unit)
	cmake_parse_arguments(EXPORT "" "" "GLOBAL_PROPERTIES" ${ARGN})
	get_property(roots GLOBAL PROPERTY DARLING_UNIT_DIRS_${unit})
	if (NOT roots)
		message(FATAL_ERROR "darling_export_unit(${unit}): no directory was added with darling_add_unit(${unit} ...)")
	endif ()
	set(queue ${roots})
	set(targets "")
	set(imported_targets "")
	set(ninja_targets "")
	foreach (root IN LISTS roots)
		file(RELATIVE_PATH rel "${CMAKE_BINARY_DIR}" "${root}")
		list(APPEND ninja_targets "${rel}/all")
	endforeach ()
	while (queue)
		list(POP_FRONT queue dir)
		get_property(dir_targets DIRECTORY "${dir}" PROPERTY BUILDSYSTEM_TARGETS)
		get_property(dir_imported DIRECTORY "${dir}" PROPERTY IMPORTED_TARGETS)
		get_property(subdirs DIRECTORY "${dir}" PROPERTY SUBDIRECTORIES)
		list(APPEND targets ${dir_targets})
		list(APPEND imported_targets ${dir_imported})
		list(APPEND queue ${subdirs})
	endwhile ()

	set(out "# Written by darling_export_unit(${unit})\n")
	string(APPEND out "if (NOT \"\${CMAKE_BINARY_DIR}\" STREQUAL \"${CMAKE_BINARY_DIR}\")\n"
		"\tmessage(FATAL_ERROR \"The unit ${unit} was built in ${CMAKE_BINARY_DIR}, not in \${CMAKE_BINARY_DIR}\")\n"
		"endif ()\n")
	# What the unit was built with: the files are used as they are, so a build with other slices, another
	# compiler or another source tree must not import them (the commit of the sources is checked by whoever
	# stores and restores the unit, which knows the git ids; see tools/ci/subrepo_ci.py).
	foreach (check IN ITEMS DARLING_ARCHS CMAKE_C_COMPILER_ID CMAKE_C_COMPILER_VERSION CMAKE_SOURCE_DIR)
		string(APPEND out "if (NOT \"\${${check}}\" STREQUAL [==[${${check}}]==])\n"
			"\tmessage(FATAL_ERROR \"The unit ${unit} was built with ${check}=\" [==[${${check}}]==] \", not \${${check}}\")\n"
			"endif ()\n")
	endforeach ()
	foreach (t IN LISTS targets)
		get_target_property(type ${t} TYPE)
		set(interface "")
		if (type STREQUAL "SHARED_LIBRARY" OR type STREQUAL "MODULE_LIBRARY")
			string(REPLACE "_LIBRARY" "" kind "${type}")
			string(APPEND out "add_library(${t} ${kind} IMPORTED GLOBAL)\n"
				"set_target_properties(${t} PROPERTIES IMPORTED_LOCATION \"$<TARGET_FILE:${t}>\")\n")
		elseif (type STREQUAL "STATIC_LIBRARY")
			string(APPEND out "add_library(${t} STATIC IMPORTED GLOBAL)\n"
				"set_target_properties(${t} PROPERTIES IMPORTED_LOCATION \"$<TARGET_FILE:${t}>\")\n")
		elseif (type STREQUAL "EXECUTABLE")
			string(APPEND out "add_executable(${t} IMPORTED GLOBAL)\n"
				"set_target_properties(${t} PROPERTIES IMPORTED_LOCATION \"$<TARGET_FILE:${t}>\")\n")
		elseif (type STREQUAL "OBJECT_LIBRARY")
			string(APPEND out "add_library(${t} OBJECT IMPORTED GLOBAL)\n")
		elseif (type STREQUAL "INTERFACE_LIBRARY")
			string(APPEND out "add_library(${t} INTERFACE IMPORTED GLOBAL)\n")
		else ()
			# a custom target: its files are in the build directory
			string(APPEND out "add_custom_target(${t})\n")
			continue()
		endif ()
		# what linking a library brings in: libSystem's interface has libc++ and libc++abi, which a program that
		# links libSystem does not name (shared and interface libraries: the interface of a static library is
		# written with LINK_ONLY, which a description cannot evaluate)
		set(props INTERFACE_INCLUDE_DIRECTORIES INTERFACE_SYSTEM_INCLUDE_DIRECTORIES INTERFACE_COMPILE_DEFINITIONS INTERFACE_COMPILE_OPTIONS)
		if (type STREQUAL "SHARED_LIBRARY" OR type STREQUAL "MODULE_LIBRARY" OR type STREQUAL "INTERFACE_LIBRARY")
			list(APPEND props INTERFACE_LINK_LIBRARIES)
		endif ()
		foreach (prop IN LISTS props)
			string(APPEND out "set_property(TARGET ${t} PROPERTY ${prop} \"$<TARGET_PROPERTY:${t},${prop}>\")\n")
		endforeach ()
	endforeach ()
	foreach (t IN LISTS imported_targets)
		# the imported targets of a find_package() of the unit's directory are not visible from here
		if (NOT TARGET ${t})
			continue ()
		endif ()
		get_target_property(type ${t} TYPE)
		get_target_property(location ${t} IMPORTED_LOCATION)
		if (type STREQUAL "SHARED_LIBRARY" OR type STREQUAL "STATIC_LIBRARY")
			string(REPLACE "_LIBRARY" "" kind "${type}")
			string(APPEND out "add_library(${t} ${kind} IMPORTED GLOBAL)\n"
				"set_target_properties(${t} PROPERTIES IMPORTED_LOCATION \"${location}\")\n")
		endif ()
	endforeach ()
	foreach (property IN LISTS EXPORT_GLOBAL_PROPERTIES)
		get_property(is_set GLOBAL PROPERTY ${property} SET)
		if (NOT is_set)
			message(FATAL_ERROR "darling_export_unit(${unit}): the global property ${property} is not set")
		endif ()
		get_property(value GLOBAL PROPERTY ${property})
		string(APPEND out "set_property(GLOBAL PROPERTY ${property} [==[${value}]==])\n")
	endforeach ()
	file(MAKE_DIRECTORY "${DARLING_UNITS_DIR}")
	file(GENERATE OUTPUT "${DARLING_UNITS_DIR}/${unit}.cmake" CONTENT "${out}")
	string(REPLACE ";" "\n" ninja_lines "${ninja_targets}")
	file(WRITE "${DARLING_UNITS_DIR}/${unit}.targets" "${ninja_lines}\n")
endfunction()

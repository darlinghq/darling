# Copyright (C) 2026 Lubos Dolezel
#
# Links against interface files instead of dylibs.
#
# A dylib is linked again whenever one of its objects changes, and CMake makes every image that links
# it depend on the dylib file, so a change inside one function used to link everything that uses the
# library again (about a thousand images for libsystem_c), each followed by its own ppc merge and
# install. What another image gets from a dylib when it is linked is much less than the file: the
# install name and versions, the exported symbols and their kinds, what the dylib re-exports, and a
# few other load commands. src/buildtools/macho-interface writes that to an interface file after
# each link, only when it changes, and the images that link the dylib depend on the interface file:
#
#   - every image linked by use_ld64 gets LINK_DEPENDS_NO_SHARED, so that it no longer depends on the
#     files of the shared libraries it links, and LINK_DEPENDS on their interface files instead;
#   - every dylib linked by use_ld64 writes ${CMAKE_BINARY_DIR}/interfaces/<target>.interface in a
#     POST_BUILD step. The file is a byproduct of the link, which makes ninja check after the link
#     whether it changed (restat) and skip the images that link the dylib when it did not;
#   - a dylib's interface takes in the interfaces of the libraries it re-exports (when they are among
#     what it is linked with), so that a library linking an umbrella is linked again when one of the
#     re-exported libraries changes its interface;
#   - darling_lipo() writes an interface for the fat file of an IMPORTED SHARED library.
#
# The ppc slices do the same in darling_ppc.cmake (PPC_INTERFACE). Shared libraries that have no
# interface file (not linked here) are still depended on as files. A project that has no
# macho-interface target (the stand-in projects of some tests) writes no interface files and keeps
# depending on the files.

include_guard(GLOBAL)

# darling_interface_command(<out-var> <interface file> <mach-o file> [<interface inputs>...]):
# the COMMAND arguments that write <interface file> for <mach-o file>.
function(darling_interface_command out iface file)
	set(${out} "$<TARGET_FILE:macho-interface>" "${iface}" "${file}" ${ARGN} PARENT_SCOPE)
endfunction()

# darling_add_interface(<target>): <target>, a shared library linked by use_ld64, writes its
# interface file after each link.
function(darling_add_interface target)
	get_target_property(aliased ${target} ALIASED_TARGET)
	if (aliased)
		set(target ${aliased})
	endif ()
	get_target_property(existing ${target} DARLING_INTERFACE_FILE)
	if (existing OR NOT TARGET macho-interface)
		return()
	endif ()
	set(iface "${CMAKE_BINARY_DIR}/interfaces/${target}.interface")
	darling_interface_command(cmd "${iface}" "$<TARGET_FILE:${target}>"
		"$<TARGET_PROPERTY:${target},DARLING_INTERFACE_INPUTS>")
	add_custom_command(TARGET ${target} POST_BUILD
		COMMAND ${cmd}
		BYPRODUCTS "${iface}"
		VERBATIM COMMAND_EXPAND_LISTS)
	add_dependencies(${target} macho-interface)
	set_target_properties(${target} PROPERTIES DARLING_INTERFACE_FILE "${iface}")
	set_property(GLOBAL APPEND PROPERTY DARLING_INTERFACE_TARGETS ${target})
endfunction()

# darling_link_through_interfaces(<target>): <target>, an image linked by use_ld64, depends on the
# interface files of the shared libraries it links rather than on their files (set up at the end of
# the configure run, when every target and its link libraries are known).
function(darling_link_through_interfaces target)
	set_target_properties(${target} PROPERTIES LINK_DEPENDS_NO_SHARED ON)
	set_property(GLOBAL APPEND PROPERTY DARLING_INTERFACE_LINKING_TARGETS ${target})
endfunction()

# _darling_interface_expected_file(<out-var> <target>): where a shared library target's file is
# written, worked out from its properties for finding the libraries that other targets re-export by
# path in their link flags. Empty when it cannot be known without generator expressions.
function(_darling_interface_expected_file out target)
	set(${out} "" PARENT_SCOPE)
	get_target_property(imported ${target} IMPORTED)
	if (imported)
		get_target_property(location ${target} IMPORTED_LOCATION)
		if (location AND NOT location MATCHES "\\$<")
			set(${out} "${location}" PARENT_SCOPE)
		endif ()
		return()
	endif ()
	get_target_property(dir ${target} LIBRARY_OUTPUT_DIRECTORY)
	if (NOT dir)
		get_target_property(dir ${target} BINARY_DIR)
	endif ()
	get_target_property(name ${target} OUTPUT_NAME)
	if (NOT name)
		set(name ${target})
	endif ()
	get_target_property(prefix ${target} PREFIX)
	if (prefix STREQUAL "prefix-NOTFOUND")
		set(prefix "lib")
	endif ()
	get_target_property(suffix ${target} SUFFIX)
	if (suffix STREQUAL "suffix-NOTFOUND")
		set(suffix ".dylib")
	endif ()
	set(file "${dir}/${prefix}${name}${suffix}")
	if (NOT file MATCHES "\\$<")
		set(${out} "${file}" PARENT_SCOPE)
	endif ()
endfunction()

# _darling_interface_link_closure(<out-var> <target>): the shared library targets that <target>
# links, directly or through the INTERFACE_LINK_LIBRARIES of what it links, together with those that
# its link flags name in $<TARGET_FILE:...> or re-export by path.
function(_darling_interface_link_closure out target)
	get_target_property(items ${target} LINK_LIBRARIES)
	if (NOT items)
		set(items "")
	endif ()
	set(found "")
	set(seen "")

	# what the link flags name: $<TARGET_FILE:x> anywhere, and the files of -reexport_library and
	# the like given by path
	set(flags "")
	foreach (prop LINK_FLAGS LINK_OPTIONS LINK_LIBRARIES)
		get_target_property(value ${target} ${prop})
		if (value)
			string(APPEND flags " ${value}")
		endif ()
	endforeach ()
	string(REGEX MATCHALL "\\$<TARGET_(LINKER_)?FILE:[^>]+>" refs "${flags}")
	foreach (ref IN LISTS refs)
		string(REGEX REPLACE "^\\$<TARGET_(LINKER_)?FILE:([^>]+)>$" "\\2" name "${ref}")
		list(APPEND items "${name}")
	endforeach ()
	string(REGEX MATCHALL "-(reexport|upward|weak|lazy)_library[ ,;]+(-Wl,)?\"?[^ \",;]+" refs "${flags}")
	foreach (ref IN LISTS refs)
		string(REGEX REPLACE "^-(reexport|upward|weak|lazy)_library[ ,;]+(-Wl,)?\"?" "" path "${ref}")
		# the same file however it is spelled (a path with "..")
		get_filename_component(path "${path}" ABSOLUTE)
		get_property(by_path GLOBAL PROPERTY "_DARLING_INTERFACE_TARGET_OF_${path}")
		if (by_path)
			list(APPEND items "${by_path}")
		endif ()
	endforeach ()

	while (items)
		list(POP_FRONT items item)
		if (item MATCHES "^\\$<LINK_ONLY:(.+)>$")
			set(item "${CMAKE_MATCH_1}")
		endif ()
		if (item MATCHES "\\$<")
			# a generator expression: the targets it names, of which some may be linked
			string(REGEX MATCHALL "[A-Za-z0-9_.+-]+" names "${item}")
			foreach (name IN LISTS names)
				if (TARGET "${name}" AND NOT name IN_LIST seen)
					list(APPEND items "${name}")
				endif ()
			endforeach ()
			continue()
		endif ()
		if (NOT TARGET "${item}")
			continue()
		endif ()
		get_target_property(aliased "${item}" ALIASED_TARGET)
		if (aliased)
			set(item "${aliased}")
		endif ()
		if (item IN_LIST seen OR item STREQUAL target)
			continue()
		endif ()
		list(APPEND seen "${item}")
		get_target_property(type "${item}" TYPE)
		if (type STREQUAL "SHARED_LIBRARY")
			list(APPEND found "${item}")
		endif ()
		if (type MATCHES "^(SHARED_LIBRARY|STATIC_LIBRARY|OBJECT_LIBRARY|INTERFACE_LIBRARY|UNKNOWN_LIBRARY)$")
			get_target_property(more "${item}" INTERFACE_LINK_LIBRARIES)
			if (more)
				list(APPEND items ${more})
			endif ()
		endif ()
	endwhile ()
	set(${out} "${found}" PARENT_SCOPE)
endfunction()

function(_darling_interface_finalize)
	get_property(targets GLOBAL PROPERTY DARLING_INTERFACE_LINKING_TARGETS)
	if (NOT targets)
		return()
	endif ()
	list(REMOVE_DUPLICATES targets)

	# the files of the libraries with interfaces, for those re-exported by path
	get_property(with_interface GLOBAL PROPERTY DARLING_INTERFACE_TARGETS)
	foreach (lib IN LISTS with_interface)
		_darling_interface_expected_file(file ${lib})
		if (file)
			get_filename_component(file "${file}" ABSOLUTE)
			set_property(GLOBAL PROPERTY "_DARLING_INTERFACE_TARGET_OF_${file}" ${lib})
		endif ()
	endforeach ()

	foreach (target IN LISTS targets)
		_darling_interface_link_closure(libs ${target})
		set(inputs "")
		set(files "")
		foreach (lib IN LISTS libs)
			get_target_property(iface ${lib} DARLING_INTERFACE_FILE)
			if (iface)
				list(APPEND inputs "${iface}")
			else ()
				# not linked here (or by a rule without an interface): depend on the file as before
				list(APPEND files "$<TARGET_FILE:${lib}>")
			endif ()
		endforeach ()
		if (inputs OR files)
			set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS ${inputs} ${files})
		endif ()
		set_property(TARGET ${target} APPEND PROPERTY DARLING_INTERFACE_INPUTS ${inputs})
	endforeach ()
endfunction()

# (a script run with cmake -P that includes these files, such as tests/architecture.cmake, has no targets)
if (NOT CMAKE_SCRIPT_MODE_FILE)
	cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL _darling_interface_finalize)
endif ()

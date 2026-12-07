if(COMMAND cmake_policy)
    cmake_policy(SET CMP0003 NEW)
    cmake_policy(SET CMP0011 NEW)
endif(COMMAND cmake_policy)

include(use_ld64)
include(CMakeParseArguments)
include(dsym)
include(architecture)

# _darling_select_archs(<out-var> <32bit-only> <64bit-only> <archs>): the enabled slices, keeping
# only the 32-bit or 64-bit ones when asked to and only those in <archs> when it is not empty.
function(_darling_select_archs out only_32 only_64 archs)
	set(filter "")
	if (only_32)
		list(APPEND filter 32BIT_ONLY)
	endif ()
	if (only_64)
		list(APPEND filter 64BIT_ONLY)
	endif ()
	darling_archs(selected ${filter})
	if (archs)
		set(wanted ${selected})
		set(selected "")
		foreach (arch IN LISTS wanted)
			if (arch IN_LIST archs)
				list(APPEND selected ${arch})
			endif ()
		endforeach ()
	endif ()
	set(${out} "${selected}" PARENT_SCOPE)
endfunction()

# _darling_lib_archs(<out-var>): the slices add_darling_library() builds, from the variables a
# caller may set around it: DARLING_LIB_ARCHS (a list of slices), DARLING_LIB_32BIT_ONLY and
# DARLING_LIB_64BIT_ONLY. Without them, every enabled slice.
function(_darling_lib_archs out)
	_darling_select_archs(selected "${DARLING_LIB_32BIT_ONLY}" "${DARLING_LIB_64BIT_ONLY}" "${DARLING_LIB_ARCHS}")
	set(${out} "${selected}" PARENT_SCOPE)
endfunction()

FUNCTION(add_darling_library name)
	foreach(f IN LISTS ARGN)
		set(files ${files} ${f})
	endforeach(f)

	set(CMAKE_SKIP_RPATH TRUE)
	_darling_lib_archs(lib_archs)
	if (NOT lib_archs)
		darling_skip_empty_slices(skipped "add_darling_library(${name})")
		darling_make_skipped_target(${name})
		return()
	endif ()
	add_library(${name} SHARED ${files})

	# Link using Apple's ld64
	set_target_properties(${name} PROPERTIES
		SUFFIX ".dylib"
		NO_SONAME TRUE)

	set_target_properties(${name} PROPERTIES PREFIX "lib")

	set_property(TARGET ${name} APPEND_STRING PROPERTY
		LINK_FLAGS " ${CMAKE_SHARED_LINKER_FLAGS} -nostdlib")

	if (DYLIB_INSTALL_NAME)
		set_property(TARGET ${name} APPEND_STRING PROPERTY
			LINK_FLAGS " -Wl,-dylib_install_name,${DYLIB_INSTALL_NAME} ")
	endif (DYLIB_INSTALL_NAME)
	if (DYLIB_COMPAT_VERSION)
		set_property(TARGET ${name} APPEND_STRING PROPERTY
			LINK_FLAGS " -Wl,-compatibility_version,${DYLIB_COMPAT_VERSION} ")
	else (DYLIB_COMPAT_VERSION)
		set_property(TARGET ${name} APPEND_STRING PROPERTY
			LINK_FLAGS " -Wl,-compatibility_version,1.0.0 ")
	endif (DYLIB_COMPAT_VERSION)
	if (DYLIB_CURRENT_VERSION)
		set_property(TARGET ${name} APPEND_STRING PROPERTY
			LINK_FLAGS " -Wl,-current_version,${DYLIB_CURRENT_VERSION} ")
	endif (DYLIB_CURRENT_VERSION)

	set_property(TARGET ${name} APPEND_STRING PROPERTY COMPILE_FLAGS  " -B ${CMAKE_BINARY_DIR}/src/external/cctools-port/cctools/misc/")
	add_dependencies(${name} lipo)

	darling_arch_flags(lib_arch_flags ${lib_archs})
	set_property(TARGET ${name} APPEND_STRING PROPERTY COMPILE_FLAGS " ${lib_arch_flags}")
	set_property(TARGET ${name} APPEND_STRING PROPERTY LINK_FLAGS " ${lib_arch_flags}")

	use_ld64(${name})

	if ((NOT NO_DSYM) AND (NOT ${name}_NO_DSYM))
		dsym(${name})
	endif ((NOT NO_DSYM) AND (NOT ${name}_NO_DSYM))
ENDFUNCTION(add_darling_library)

# _darling_fat_header_dependencies(<target>): makes the objects of a fat target depend on the headers that sit next to their sources.
#
# A compile with several -arch options makes the compiler write the header dependencies of every slice into the same depfile, and the
# slice that is compiled last keeps its list. A source that includes a header for some slices only (a 32-bit-only file includes its
# private headers under #ifndef __LP64__) then loses it from the depfile when the 64-bit slice is last, and ninja does not rebuild the
# object when that header changes (QD objects stayed stale after a change of QDPortPrivate.h and mixed two struct layouts). The headers
# found in the directory of each source are therefore listed as dependencies of its object file as well. The list is made when cmake
# runs, so a header that is added later is tracked from the next configure.
function(_darling_fat_header_dependencies target)
	get_target_property(sources ${target} SOURCES)
	get_target_property(source_dir ${target} SOURCE_DIR)
	if (NOT sources OR NOT source_dir)
		return()
	endif ()
	foreach (source IN LISTS sources)
		if (source MATCHES "^\\$<" OR NOT source MATCHES "\\.(c|cc|cpp|cxx|m|mm)$")
			continue()
		endif ()
		get_filename_component(abs_source "${source}" ABSOLUTE BASE_DIR "${source_dir}")
		get_filename_component(dir "${abs_source}" DIRECTORY)
		get_property(headers GLOBAL PROPERTY _DARLING_FAT_HEADERS_${dir} SET)
		if (NOT headers)
			file(GLOB dir_headers LIST_DIRECTORIES false "${dir}/*.h" "${dir}/*.hpp" "${dir}/*.inc")
			set_property(GLOBAL PROPERTY _DARLING_FAT_HEADERS_${dir} "${dir_headers}")
		endif ()
		get_property(headers GLOBAL PROPERTY _DARLING_FAT_HEADERS_${dir})
		if (headers)
			set_property(SOURCE "${abs_source}" TARGET_DIRECTORY ${target} APPEND PROPERTY OBJECT_DEPENDS ${headers})
		endif ()
	endforeach ()
endfunction()

# make_fat(<target>...): builds the targets for every enabled slice. An executable of add_darling_executable() that was
# skipped for lack of a 64-bit slice (DARLING_NO_SLICE) is built then, for the slices that are enabled.
FUNCTION(make_fat)
	darling_arch_flags(fat_arch_flags ${DARLING_ARCHS})
	foreach(tgt ${ARGV})
		get_target_property(no_slice ${tgt} DARLING_NO_SLICE)
		get_target_property(tgt_type ${tgt} TYPE)
		if (no_slice AND tgt_type STREQUAL "EXECUTABLE")
			set_target_properties(${tgt} PROPERTIES EXCLUDE_FROM_ALL FALSE DARLING_NO_SLICE FALSE)
		endif ()
	endforeach(tgt)
	set_property(TARGET ${ARGV} APPEND_STRING PROPERTY
		COMPILE_FLAGS " -B ${CMAKE_BINARY_DIR}/src/external/cctools-port/cctools/misc/ ${fat_arch_flags}")
	set_property(TARGET ${ARGV} APPEND_STRING PROPERTY
		LINK_FLAGS " ${fat_arch_flags}")
	foreach(tgt ${ARGV})
		add_dependencies(${tgt} lipo)
		_darling_fat_header_dependencies(${tgt})
	endforeach(tgt)
	darling_note_fat_targets(${ARGV})
ENDFUNCTION(make_fat)

# The executables that have every enabled slice, 32-bit ones included (make_fat()), unlike the other executables of
# add_darling_executable(), which have the 64-bit slices only. A build of one slice (the units of the CI) has to tell
# them apart: their file names are written to fat-executables.txt in the build directory.
function(darling_note_fat_targets)
	set_property(GLOBAL APPEND PROPERTY DARLING_FAT_TARGETS ${ARGN})
	get_property(deferred GLOBAL PROPERTY DARLING_FAT_TARGETS_DEFERRED)
	if (NOT deferred AND NOT CMAKE_VERSION VERSION_LESS 3.19)
		set_property(GLOBAL PROPERTY DARLING_FAT_TARGETS_DEFERRED TRUE)
		cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL darling_write_fat_targets)
	endif ()
endfunction()

function(darling_write_fat_targets)
	get_property(targets GLOBAL PROPERTY DARLING_FAT_TARGETS)
	set(content "")
	foreach (t IN LISTS targets)
		if (TARGET ${t})
			get_target_property(type ${t} TYPE)
			if (type STREQUAL "EXECUTABLE")
				string(APPEND content "$<TARGET_FILE_NAME:${t}>\n")
			endif ()
		endif ()
	endforeach ()
	file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/fat-executables.txt" CONTENT "${content}")
endfunction()

# add_circular(name ...)
#
# Creates a shared library with circular/mutual dependencies on other libraries.
#
# Typical use: circular dependencies between libs in /usr/lib/system
#
# Parameters:
# * SOURCES: Sources to build the library from. This function will internally create an object library for them.
# * OBJECTS: Object libraries to build the library from. (Because we cannot add object libraries into object libraries.)
# * SIBLINGS: Which "circular" libraries we should link against in the final pass.
#             All specified libs must also be built with this function!
# * STRONG_SIBLINGS: Which "circular" libraries we should link against in the 1st pass.
#             Only use for special cases, e.g. if this library reexports from this strong siblibg
#             and another sibling depends on this reexport's existence.
# * DEPENDENCIES: Which standard libraries we should link against.
# * LINK_FLAGS: Extra linker flags, e.g. an alias list
# * UPWARD: Add an upward dependency. This affects initialization order. The specified dependency will only be
#             loaded and initialized after the current library is fully loaded. This is needed to break
#             certain dependency issues, esp. if a libSystem sublibrary depends on a library that depends on libSystem
#             and has initializers. dyld bails out unless this dependency is upward.
# * PPC: Also build the ppc slice of the library with the GCC toolchain (only when DARLING_PPC is ON) and
#             add it to the fat file; see cmake/darling_ppc.cmake. This is the whitelist: a library without
#             PPC has no ppc slice. The ppc slice is built from PPC_SOURCES when given, otherwise from SOURCES
#             (OBJECTS are clang's and cannot be used), and linked to the ppc builds of PPC_SIBLINGS (the
#             ppc libraries it is circular with) and of PPC_REEXPORT (re-exported). Undefined symbols are
#             left to be looked up at run time, as not every sibling has a ppc build.
#             PPC_LINK_OPTIONS are options for ld64 (not -Wl,). PPC_STRICT links the ppc slice without ALLOW_UNDEFINED.
#             PPC_OBJECT_LIBRARIES names object libraries (DARLING_PPC_OBJECT_TARGETS) whose ppc objects are linked too.
#             PPC_DEFINITIONS and PPC_OPTIONS are extra -D definitions and compiler options for the ppc slice.
#             PPC_INCLUDE_DIRECTORIES are searched before the directory's include directories in the ppc slice.
# * STRONG_DEPENDENCIES: Which regular dependencies we should link against in the firstpass.
#             Just like STRONG_SIBLINGS, this should only be used in special cases. The intended use case is when
#             another sibling depends on symbols linked into this sibling from dependencies (usually static libraries).
#             Current use case is for Security to link to its static libraries in the firstpass,
#             because coretls_cfhelpers depends on them.
FUNCTION(add_circular name)
	cmake_parse_arguments(CIRCULAR "FAT;PPC;PPC_STRICT" "LINK_FLAGS" "SOURCES;OBJECTS;SIBLINGS;STRONG_SIBLINGS;DEPENDENCIES;UPWARD;STRONG_DEPENDENCIES;PPC_SOURCES;PPC_OBJECT_LIBRARIES;PPC_SIBLINGS;PPC_REEXPORT;PPC_DEFINITIONS;PPC_INCLUDE_DIRECTORIES;PPC_OPTIONS;PPC_LINK_OPTIONS" ${ARGN})
	#message(STATUS "${name} sources: ${CIRCULAR_SOURCES}")
	#message(STATUS "${name} siblings ${CIRCULAR_SIBLINGS}")
	#message(STATUS "${name} deps: ${CIRCULAR_DEPENDENCIES}")

	set(all_objects "${CIRCULAR_OBJECTS}")

	# First create an object library for all sources with the aim to avoid rebuild
	if (CIRCULAR_SOURCES)
		add_library("${name}_obj" OBJECT ${CIRCULAR_SOURCES})
		if (CIRCULAR_FAT)
			make_fat("${name}_obj")
		endif (CIRCULAR_FAT)
		set(all_objects "${all_objects};$<TARGET_OBJECTS:${name}_obj>")
	endif (CIRCULAR_SOURCES)

	# Then create a shared Darling library, while ignoring all dependencies and using flat namespace
	add_darling_library("${name}_firstpass" SHARED ${all_objects})
	get_target_property(firstpass_skipped "${name}_firstpass" DARLING_NO_SLICE)
	if (firstpass_skipped)
		darling_make_skipped_target(${name})
		return()
	endif ()
	set_property(TARGET "${name}_firstpass" APPEND_STRING PROPERTY LINK_FLAGS " ${CIRCULAR_LINK_FLAGS} -Wl,-flat_namespace -Wl,-undefined,suppress")

	foreach(dep ${CIRCULAR_STRONG_SIBLINGS})
		target_link_libraries("${name}_firstpass" PRIVATE "${dep}_firstpass")
	endforeach(dep)

	# strong dependencies are linked in the firstpass
	target_link_libraries("${name}_firstpass" PRIVATE ${CIRCULAR_STRONG_DEPENDENCIES})
	
	if (CIRCULAR_FAT)
		make_fat("${name}_firstpass")
	endif (CIRCULAR_FAT)

	# Then build the final product while linking against firstpass libraries
	add_darling_library(${name} SHARED ${all_objects})

	foreach(dep ${CIRCULAR_SIBLINGS})
		target_link_libraries("${name}" PRIVATE "${dep}_firstpass")
	endforeach(dep)
	foreach(dep ${CIRCULAR_UPWARD})
		#get_property(lib_location TARGET ${dep} PROPERTY LOCATION_${CMAKE_BUILD_TYPE})
		#set_property(TARGET "${name}" APPEND_STRING PROPERTY LINK_FLAGS " -Wl,-upward_library,${lib_location}")
		target_link_libraries("${name}" PRIVATE -Wl,-upward_library,$<TARGET_FILE:${dep}_firstpass>)
		add_dependencies("${name}" "${dep}_firstpass")
	endforeach(dep)
	
	get_property(dylib_files GLOBAL PROPERTY FIRSTPASS_MAP)
	set_property(TARGET "${name}" APPEND_STRING PROPERTY LINK_FLAGS " ${CIRCULAR_LINK_FLAGS}")

	target_link_libraries("${name}" PRIVATE ${CIRCULAR_DEPENDENCIES})

	# strong dependencies are linked again in the finalpass
	target_link_libraries("${name}" PRIVATE ${CIRCULAR_STRONG_DEPENDENCIES})

	if (CIRCULAR_FAT)
		make_fat(${name})
	endif (CIRCULAR_FAT)

	if (CIRCULAR_PPC AND DARLING_PPC)
		if (CIRCULAR_PPC_SOURCES)
			set(ppc_sources ${CIRCULAR_PPC_SOURCES})
		else ()
			set(ppc_sources ${CIRCULAR_SOURCES})
		endif ()
		set(ppc_version_args "")
		if (DYLIB_CURRENT_VERSION)
			list(APPEND ppc_version_args CURRENT_VERSION ${DYLIB_CURRENT_VERSION})
		endif ()
		if (DYLIB_COMPAT_VERSION)
			list(APPEND ppc_version_args COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION})
		endif ()
		# a library whose symbols are all found in its siblings is linked without ALLOW_UNDEFINED: a regression shows up as a link error
		set(ppc_allow_undefined ALLOW_UNDEFINED)
		if (CIRCULAR_PPC_STRICT)
			set(ppc_allow_undefined)
		endif ()
		darling_ppc_library(${name}
			SOURCES ${ppc_sources}
			OBJECT_LIBRARIES ${CIRCULAR_PPC_OBJECT_LIBRARIES}
			DEFINITIONS ${CIRCULAR_PPC_DEFINITIONS}
			INCLUDE_DIRECTORIES ${CIRCULAR_PPC_INCLUDE_DIRECTORIES}
			COMPILE_OPTIONS ${CIRCULAR_PPC_OPTIONS}
			LINK_OPTIONS ${CIRCULAR_PPC_LINK_OPTIONS}
			INSTALL_NAME ${DYLIB_INSTALL_NAME}
			STATIC_LIBGCC
			${ppc_version_args}
			FIRSTPASS_SIBLINGS ${CIRCULAR_PPC_SIBLINGS}
			REEXPORT ${CIRCULAR_PPC_REEXPORT}
			${ppc_allow_undefined})
		darling_ppc_merge(${name} ${name})
	endif ()
ENDFUNCTION(add_circular)

# add_darling_object_library(<name> [32BIT_ONLY | 64BIT_ONLY] <sources>...)
# add_darling_object_library(<name> [32BIT_ONLY | 64BIT_ONLY] [ARCHS <arch>...] SOURCES <sources>...)
#
# An object library compiled for every enabled slice, or only for the enabled 32-bit or 64-bit
# slices, or only for those of ARCHS that are enabled. The object files are fat when that is more
# than one slice. With ARCHS the sources follow SOURCES.
function(add_darling_object_library name)
	cmake_parse_arguments(OBJECT_LIB "32BIT_ONLY;64BIT_ONLY" "" "ARCHS;SOURCES" ${ARGN})
	foreach(f IN LISTS OBJECT_LIB_UNPARSED_ARGUMENTS OBJECT_LIB_SOURCES)
		set(files ${files} ${f})
	endforeach(f)

	_darling_select_archs(object_archs "${OBJECT_LIB_32BIT_ONLY}" "${OBJECT_LIB_64BIT_ONLY}" "${OBJECT_LIB_ARCHS}")
	if (("ARCHS" IN_LIST ARGN AND NOT OBJECT_LIB_ARCHS) OR NOT object_archs)
		darling_skip_empty_slices(skipped "add_darling_object_library(${name})")
		darling_make_skipped_target(${name})
		return()
	endif ()

	add_library(${name} OBJECT ${files})
	if (DARLING_PPC AND name IN_LIST DARLING_PPC_OBJECT_TARGETS)
		darling_ppc_object_library(${name})
	endif ()
	add_dependencies(${name} lipo)
	# Set through COMPILE_OPTIONS rather than COMPILE_FLAGS: a caller that sets COMPILE_FLAGS on the
	# library afterwards (for a -D, say) replaces that property, which would silently drop the
	# slices and leave an object file for the default slice only.
	target_compile_options(${name} PRIVATE "SHELL:-B ${CMAKE_BINARY_DIR}/src/external/cctools-port/cctools/misc/")

	foreach (arch IN LISTS object_archs)
		target_compile_options(${name} PRIVATE "SHELL:-arch ${arch}")
	endforeach ()
endfunction(add_darling_object_library)

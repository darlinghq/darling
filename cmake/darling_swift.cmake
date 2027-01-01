# Copyright (C) 2026 Lubos Dolezel
#
# Builds Swift SDK overlay dylibs (libswiftDarwin.dylib and friends) from source with the Swift toolchain
# found by swift_toolchain.cmake, cross-compiling for macOS: swiftc compiles the sources against Darling's
# source-tree SDK, and the object is linked by Darling's ld64 like any other Darling dylib.
#
# The overlays have the 64-bit slices of DARLING_ARCHS (the Swift runtime has no 32-bit slice). Each slice is
# compiled on its own, against that architecture's stdlib interfaces and with its own module directory
# (${DARLING_SWIFT_MODULE_DIR}/<arch>), and the objects of the slices are joined with lipo before the link.
#
# add_darling_swift_library(<Module>
#     SOURCES <swift sources>
#     [FLAGS <extra swiftc -frontend flags>]
#     [MODULES <overlay Modules this one imports; built by this function earlier>]
#     [WEAK_MODULES <overlay Modules that are imported like MODULES but whose dylib is linked weakly (the load
#                    command is LC_LOAD_WEAK_DYLIB), for dependencies that macOS also links weakly>]
#     [OBJECTS <objects from add_darling_swift_object linked into the dylib>]
#     [LINK_FLAGS <extra linker flags>]
#     [NATIVE_SOURCES <C/C++/Objective-C sources linked into the same dylib>]
#     [NATIVE_FLAGS <compile flags for NATIVE_SOURCES>]
#     [LIBRARIES <extra link libraries/targets>]
#     [INSTALL_NAME <name>]
#     [FRAMEWORK | PRIVATE_FRAMEWORK])
#
# creates the target swift<Module> (libswift<Module>.dylib, install name /usr/lib/swift/libswift<Module>.dylib)
# and the module <Module>.swiftmodule in ${DARLING_SWIFT_MODULE_DIR}/<arch> for overlays that import it.
#
# With FRAMEWORK the library is the binary of a framework instead (Combine): it is built as
# <Module>.framework/Versions/A/<Module> in the current binary directory, has the install name
# in the public framework directory, or the private framework directory with PRIVATE_FRAMEWORK. INSTALL_NAME
# can override the default binary name. The library is installed
# with the Versions/Current and top-level symlinks. The target keeps the name swift<Module>. The module's
# autolink entry names -lswift<Module>, so a libswift<Module>.dylib symlink to the binary is created next to it
# (the directory every overlay already searches with -L).
#
# Compilation is parallel. A module with at least DARLING_SWIFT_PARALLEL_MIN_SOURCES sources is compiled by the swiftc
# driver in batch mode (-j DARLING_SWIFT_JOBS): every source file gets its own object file and the files are compiled
# concurrently, instead of one single-threaded whole-module frontend job. The type-checking and SIL optimisation
# that dominate a whole-module build are not split by -num-threads (that only parallelises LLVM code generation), so
# per-file jobs are the only way to use more than one core. The price is that the optimiser sees one file at a time
# (about three times the CPU time and a slightly larger dylib). The module interface and the dylib's export table are
# unchanged. With DARLING_SWIFT_WMO=ON (packaging and CI builds), DARLING_SWIFT_JOBS=1 or for small modules the
# whole-module job is used.
#
# Required variables: SWIFT_TOOLCHAIN_FOUND and friends (swift_toolchain.cmake), and
#   DARLING_SWIFT_STDLIB_MODULES  directory with <Name>.swiftmodule/<arch>-apple-macos.swiftinterface for the
#                                 Swift runtime the overlays run on
#   DARLING_SWIFT_RUNTIME_DIR     directory with the runtime's libswiftCore.dylib

include(CMakeParseArguments)
include(InstallSymlink)

cmake_host_system_information(RESULT _darling_swift_cores QUERY NUMBER_OF_LOGICAL_CORES)
set(DARLING_SWIFT_JOBS "${_darling_swift_cores}" CACHE STRING
	"Number of parallel swiftc jobs for each Swift overlay module (1: single whole-module job)")
set(DARLING_SWIFT_PARALLEL_MIN_SOURCES "16" CACHE STRING
	"Modules with fewer sources than this are compiled as one whole-module job (the build time is negligible)")
option(DARLING_SWIFT_WMO "Compile every Swift overlay module as one whole-module job (slower build, best optimisation; for packaging and CI)" OFF)
if (CMAKE_GENERATOR MATCHES "Ninja" AND NOT CMAKE_VERSION VERSION_LESS 3.15)
	# The swiftc driver runs its own jobs, so at most one module is compiled at a time to avoid oversubscribing the CPUs
	# on top of Ninja's -j. (Make has no such pool: with make -jN the module jobs can overlap.)
	set_property(GLOBAL APPEND PROPERTY JOB_POOLS darling_swift=1)
	set(_DARLING_SWIFT_JOB_POOL JOB_POOL darling_swift)
else()
	set(_DARLING_SWIFT_JOB_POOL)
endif()
set(DARLING_SWIFT_DEPLOYMENT_TARGET "26.0" CACHE INTERNAL "macOS version the Swift overlays are built for")
set(DARLING_SWIFT_SDK "${DARLING_TOP_DIRECTORY}/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk")
# Foundation's headers include <AE/AE.h>, which the SDK ships as a subframework of CoreServices.
set(DARLING_SWIFT_SDK_SUBFRAMEWORKS -Xcc -iframework -Xcc "${DARLING_SWIFT_SDK}/System/Library/Frameworks/CoreServices.framework/Frameworks")
set(DARLING_SWIFT_MODULE_DIR "${CMAKE_BINARY_DIR}/swift-overlay-modules")
set(DARLING_SWIFT_MODULE_CACHE "${CMAKE_BINARY_DIR}/swift-module-cache")

# The toolchain's own resource directory carries Linux-only module maps (dispatch, os, CoreFoundation) that would
# clash with the SDK's, so swiftc gets a resource directory with just the compiler-internal parts.
function(_darling_swift_resource_dir out)
	set(dir "${CMAKE_BINARY_DIR}/swift-resource")
	file(MAKE_DIRECTORY "${dir}")
	foreach(entry shims apinotes)
		execute_process(COMMAND "${CMAKE_COMMAND}" -E create_symlink "${SWIFT_TOOLCHAIN_USR}/lib/swift/${entry}" "${dir}/${entry}")
	endforeach()
	file(GLOB clang_dirs "${SWIFT_TOOLCHAIN_USR}/lib/clang/*")
	list(GET clang_dirs 0 clang_dir)
	execute_process(COMMAND "${CMAKE_COMMAND}" -E create_symlink "${clang_dir}" "${dir}/clang")
	set(${out} "${dir}" PARENT_SCOPE)
endfunction()

# Keep Swift backend code generation of the arm64 slice on the same ARM64 baseline as native code. The other slices
# get no CPU flag: -target-cpu names a CPU of the slice's own architecture.
function(_darling_swift_cpu_flags out arch)
	set(flags)
	if (arch STREQUAL "arm64")
		if (NOT DARLING_ARM64_CPU)
			message(FATAL_ERROR "DARLING_ARM64_CPU must name the common ARM64 CPU baseline")
		endif()
		list(APPEND flags -target-cpu "${DARLING_ARM64_CPU}")
	endif()
	set(${out} "${flags}" PARENT_SCOPE)
endfunction()

# The slices the overlays are built for
function(_darling_swift_archs out)
	set(${out} ${DARLING_ARCHS_64BIT} PARENT_SCOPE)
endfunction()

# _darling_swift_fat_objects(<name> <out var> <prefix> <arch>...)
#
# Joins the objects of the slices, given in the caller's variables <prefix>_<arch> (the same number of objects for
# every slice, in the same order), into fat objects with lipo. With one slice its objects are used as they are.
function(_darling_swift_fat_objects name out_var prefix)
	set(archs ${ARGN})
	list(LENGTH archs arch_count)
	list(GET archs 0 first_arch)
	if (arch_count EQUAL 1)
		set(${out_var} ${${prefix}_${first_arch}} PARENT_SCOPE)
		return()
	endif()
	set(fat_dir "${CMAKE_CURRENT_BINARY_DIR}/swift-objects/${name}.fat")
	file(MAKE_DIRECTORY "${fat_dir}")
	set(lipo "${CMAKE_BINARY_DIR}/src/external/cctools-port/cctools/misc/lipo")
	list(LENGTH ${prefix}_${first_arch} object_count)
	math(EXPR last "${object_count} - 1")
	set(fat_objects)
	foreach(index RANGE ${last})
		set(inputs)
		foreach(arch IN LISTS archs)
			list(GET ${prefix}_${arch} ${index} object)
			list(APPEND inputs "${object}")
		endforeach()
		set(fat "${fat_dir}/${index}.o")
		add_custom_command(
			OUTPUT "${fat}"
			COMMAND "${lipo}" -create ${inputs} -output "${fat}"
			DEPENDS ${inputs} lipo
			VERBATIM
		)
		list(APPEND fat_objects "${fat}")
	endforeach()
	set(${out_var} ${fat_objects} PARENT_SCOPE)
endfunction()

# _darling_swift_write_if_different(<file> <content>)
#
# Writes the file only when its content differs, so a re-configure leaves the timestamp alone. Ninja rebuilds
# whatever depends on a file that is newer than its outputs.
function(_darling_swift_write_if_different file content)
	set(current)
	if (EXISTS "${file}")
		file(READ "${file}" current)
	endif()
	if (NOT EXISTS "${file}" OR NOT current STREQUAL content)
		file(WRITE "${file}" "${content}")
	endif()
endfunction()

set(_DARLING_SWIFT_DEPFILE_SCRIPT "${CMAKE_CURRENT_LIST_DIR}/darling_swift_depfile.cmake")

# _darling_swift_depfile(<depfile> <target> <dependency file of swiftc>...)
#
# For add_custom_command(): sets _darling_swift_depfile_command to the command that writes <depfile> from swiftc's
# dependency files, and _darling_swift_depfile_args to the DEPFILE argument. Without them the Swift module would not
# be rebuilt when a header of the SDK that it imports changes. Both are empty with a generator that has no depfiles.
function(_darling_swift_depfile depfile target)
	set(_darling_swift_depfile_command PARENT_SCOPE)
	set(_darling_swift_depfile_args PARENT_SCOPE)
	if (NOT CMAKE_GENERATOR MATCHES "Ninja" AND CMAKE_VERSION VERSION_LESS 3.20)
		return()
	endif()
	# In a file: SwiftUI has over a thousand dependency files, and Linux on x86-64 allows 128 KiB for one argument.
	list(JOIN ARGN "\n" inputs)
	_darling_swift_write_if_different("${depfile}.inputs" "${inputs}")
	set(_darling_swift_depfile_command
		COMMAND "${CMAKE_COMMAND}" "-DDEPFILE=${depfile}" "-DTARGET=${target}" "-DINPUTS_FILE=${depfile}.inputs"
			"-DIGNORE_DIR=${DARLING_SWIFT_MODULE_CACHE}" -P "${_DARLING_SWIFT_DEPFILE_SCRIPT}"
		PARENT_SCOPE)
	set(_darling_swift_depfile_args DEPFILE "${depfile}" PARENT_SCOPE)
endfunction()

# _darling_swift_compile(<name> <out var for the objects>
#     OBJECT <object path used by the whole-module job> SOURCES <abs paths> COMMON <swiftc flags> MODULE <swiftmodule>
#     DEPENDS <files> COMMENT <text> [IR_FILTER <command>...])
#
# With IR_FILTER the module is compiled to LLVM IR, the command gets that file as its last argument and rewrites it,
# and the toolchain's clang makes the object. Whole-module only.
#
# Adds the command that compiles the sources and emits the module. Whole-module: one object (OBJECT); parallel: one
# object per source in <binary dir>/swift-objects/<name>/, listed in the out variable in the order of the sources.
# <name> is <Module>.<arch>. PER_SOURCE asks for the second however the build is configured.
function(_darling_swift_compile name out_var)
	cmake_parse_arguments(C "PER_SOURCE" "OBJECT;MODULE;COMMENT" "SOURCES;COMMON;DEPENDS;IR_FILTER" ${ARGN})
	list(LENGTH C_SOURCES source_count)
	# The depfile's paths are absolute; NEW is for the rewriting of them that CMake 3.20 does.
	if (POLICY CMP0116)
		cmake_policy(SET CMP0116 NEW)
	endif()
	if (C_PER_SOURCE OR (NOT C_IR_FILTER AND NOT DARLING_SWIFT_WMO AND DARLING_SWIFT_JOBS GREATER 1 AND NOT source_count LESS DARLING_SWIFT_PARALLEL_MIN_SOURCES))
		set(object_dir "${CMAKE_CURRENT_BINARY_DIR}/swift-objects/${name}")
		set(map "${CMAKE_CURRENT_BINARY_DIR}/swift-${name}-output-file-map.json")
		set(objects)
		set(entries)
		set(dependency_files)
		set(index 0)
		foreach(src IN LISTS C_SOURCES)
			set(object "${object_dir}/${index}.o")
			list(APPEND objects "${object}")
			list(APPEND dependency_files "${object_dir}/${index}.d")
			list(APPEND entries "\"${src}\": {\"object\": \"${object}\", \"dependencies\": \"${object_dir}/${index}.d\"}")
			math(EXPR index "${index} + 1")
		endforeach()
		list(JOIN entries ",\n  " entries)
		file(MAKE_DIRECTORY "${object_dir}")
		_darling_swift_write_if_different("${map}" "{\n  ${entries}\n}\n")
		# Large modules (SwiftUI has nearly a thousand sources) put the source list in a
		# response file: a single recipe line over Linux's 128 KiB ~MAX_ARG_STRLEN makes
		# the shell fail with "argument list too long" before swiftc even starts.
		set(source_list "${CMAKE_CURRENT_BINARY_DIR}/swift-${name}-sources.rsp")
		set(source_lines "")
		foreach(src IN LISTS C_SOURCES)
			# Quote every path: OpenSwiftUI has sources whose names contain spaces.
			string(APPEND source_lines "\"${src}\"\n")
		endforeach()
		_darling_swift_write_if_different("${source_list}" "${source_lines}")
		list(GET objects 0 first_object)
		_darling_swift_depfile("${object_dir}.d" "${first_object}" ${dependency_files})
		add_custom_command(
			OUTPUT ${objects} "${C_MODULE}"
			COMMAND "${SWIFT_COMPILER}" -c -no-whole-module-optimization -enable-batch-mode
				-j "${DARLING_SWIFT_JOBS}" -output-file-map "${map}"
				@${source_list} ${C_COMMON} -emit-module -emit-module-path "${C_MODULE}"
				-emit-dependencies -track-system-dependencies
			${_darling_swift_depfile_command}
			${_darling_swift_depfile_args}
			DEPENDS ${C_SOURCES} ${C_DEPENDS} "${map}" "${source_list}"
			COMMENT "${C_COMMENT} (${DARLING_SWIFT_JOBS} jobs)"
			${_DARLING_SWIFT_JOB_POOL}
			VERBATIM
		)
		set(${out_var} ${objects} PARENT_SCOPE)
	else()
		# The frontend is not told where the toolchain's macro plugins are (the driver passes that), so macros
		# such as @TaskLocal would not expand.
		# -Xfrontend is the driver's way of passing the option after it to the frontend; called directly, the
		# frontend takes that option as it is and refuses -Xfrontend.
		set(frontend_flags ${C_COMMON})
		list(REMOVE_ITEM frontend_flags -Xfrontend)
		# The driver emits <Module>.abi.json implicitly; -frontend only emits it when passed this flag.
		set(abi_flags)
		set(abi_output)
		if (C_MODULE MATCHES "\\.swiftmodule$")
			string(REGEX REPLACE "\\.swiftmodule$" ".abi.json" abi_json "${C_MODULE}")
			set(abi_flags -emit-abi-descriptor-path "${abi_json}")
			set(abi_output "${abi_json}")
		endif()
		_darling_swift_depfile("${C_OBJECT}.d" "${C_OBJECT}" "${C_OBJECT}.swiftdeps.d")
		set(emit -c)
		set(compiled "${C_OBJECT}")
		set(after_compile)
		if (C_IR_FILTER)
			set(emit -emit-ir)
			set(compiled "${C_OBJECT}.ll")
			list(FIND C_COMMON -target target_at)
			math(EXPR target_at "${target_at} + 1")
			list(GET C_COMMON ${target_at} target)
			# The IR is optimized already: only its code generation is left to do. Without -target, clang would
			# make an object for the host.
			set(after_compile
				COMMAND ${C_IR_FILTER} "${compiled}"
				COMMAND "${SWIFT_TOOLCHAIN_USR}/bin/clang" -target "${target}" -c -O2 -Xclang -disable-llvm-passes -Wno-override-module
					"${compiled}" -o "${C_OBJECT}")
		endif()
		add_custom_command(
			OUTPUT "${C_OBJECT}" "${C_MODULE}" ${abi_output}
			COMMAND "${SWIFT_COMPILER}" -frontend ${emit} ${C_SOURCES} ${frontend_flags}
				-plugin-path "${SWIFT_TOOLCHAIN_USR}/lib/swift/host/plugins"
				-emit-module-path "${C_MODULE}" ${abi_flags} -o "${compiled}"
				-emit-dependencies-path "${C_OBJECT}.swiftdeps.d" -track-system-dependencies
			${after_compile}
			${_darling_swift_depfile_command}
			${_darling_swift_depfile_args}
			DEPENDS ${C_SOURCES} ${C_DEPENDS}
			COMMENT "${C_COMMENT}"
			VERBATIM
		)
		set(${out_var} "${C_OBJECT}" PARENT_SCOPE)
	endif()
endfunction()

# add_darling_swift_object(<Module> SOURCES <swift sources> [FLAGS ...] [MODULES ...] [MODULE_SUBDIR <dir>]
#     [SUBDIR_MODULES <dir>/<Module> ...] [PROGRAM] [OBJECT_PER_SOURCE])
#
# PROGRAM compiles the source of a program, which has statements at its top level.
#
# Compiles an implementation-detail Swift module that is not shipped as a dylib: no library evolution, no autolink
# entries. Sets <Module>_OBJECT in the caller's scope to the object file, to pass to add_darling_swift_library(OBJECTS),
# and emits <Module>.swiftmodule into ${DARLING_SWIFT_MODULE_DIR}, or into its MODULE_SUBDIR for a module that the
# other builds must not see (their canImport() would find it). SUBDIR_MODULES names the modules it imports from such
# directories, which are searched first. With OBJECT_PER_SOURCE, <Module>_OBJECT has one object for each source, in
# their order, to link one module into several libraries.
function(add_darling_swift_object module)
	cmake_parse_arguments(SWIFTOBJ "PROGRAM;OBJECT_PER_SOURCE" "MODULE_SUBDIR" "SOURCES;FLAGS;MODULES;SUBDIR_MODULES;IR_FILTER;IR_FILTER_DEPENDS" ${ARGN})
	if (NOT SWIFT_TOOLCHAIN_FOUND OR NOT BUILD_TARGET_64BIT)
		return()
	endif()
	_darling_swift_resource_dir(resource_dir)
	file(MAKE_DIRECTORY "${DARLING_SWIFT_MODULE_CACHE}")
	set(sources)
	foreach(src IN LISTS SWIFTOBJ_SOURCES)
		get_filename_component(src "${src}" ABSOLUTE)
		list(APPEND sources "${src}")
	endforeach()
	set(per_source)
	if (SWIFTOBJ_OBJECT_PER_SOURCE)
		set(per_source PER_SOURCE)
	endif()
	_darling_swift_archs(swift_archs)
	# A program has its statements at the top level of its file.
	set(library_flag -parse-as-library)
	if (SWIFTOBJ_PROGRAM)
		set(library_flag)
	endif()
	foreach(arch IN LISTS swift_archs)
		_darling_swift_cpu_flags(cpu_flags ${arch})
		set(module_dir "${DARLING_SWIFT_MODULE_DIR}/${arch}")
		file(MAKE_DIRECTORY "${module_dir}")
		set(output_dir "${module_dir}")
		if (SWIFTOBJ_MODULE_SUBDIR)
			set(output_dir "${DARLING_SWIFT_MODULE_DIR}/${SWIFTOBJ_MODULE_SUBDIR}/${arch}")
			file(MAKE_DIRECTORY "${output_dir}")
		endif()
		set(module_deps)
		foreach(dep IN LISTS SWIFTOBJ_MODULES)
			list(APPEND module_deps "${module_dir}/${dep}.swiftmodule")
		endforeach()
		set(subdir_flags)
		foreach(dep IN LISTS SWIFTOBJ_SUBDIR_MODULES)
			get_filename_component(subdir "${dep}" DIRECTORY)
			get_filename_component(dep "${dep}" NAME)
			list(APPEND subdir_flags -I "${DARLING_SWIFT_MODULE_DIR}/${subdir}/${arch}")
			list(APPEND module_deps "${DARLING_SWIFT_MODULE_DIR}/${subdir}/${arch}/${dep}.swiftmodule")
		endforeach()
		_darling_swift_compile("${module}.${arch}" objects_${arch} ${per_source}
			OBJECT "${CMAKE_CURRENT_BINARY_DIR}/${module}.${arch}.swift.o"
			MODULE "${output_dir}/${module}.swiftmodule" SOURCES ${sources}
			DEPENDS ${module_deps} ${SWIFTOBJ_IR_FILTER_DEPENDS}
			IR_FILTER ${SWIFTOBJ_IR_FILTER}
			COMMON
				-target "${arch}-apple-macosx${DARLING_SWIFT_DEPLOYMENT_TARGET}"
				-sdk "${DARLING_SWIFT_SDK}" -resource-dir "${resource_dir}"
				${subdir_flags} -I "${module_dir}" -I "${DARLING_SWIFT_STDLIB_MODULES}"
				-module-cache-path "${DARLING_SWIFT_MODULE_CACHE}"
				-swift-version 5 -module-name "${module}" ${library_flag} -O
				${DARLING_SWIFT_SDK_SUBFRAMEWORKS}
				${cpu_flags}
				${SWIFTOBJ_FLAGS}
			COMMENT "Compiling the Swift module ${module} for ${arch}")
		set_source_files_properties(${objects_${arch}} PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
	endforeach()
	_darling_swift_fat_objects("${module}" objects objects ${swift_archs})
	set_source_files_properties(${objects} PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
	set(${module}_OBJECT ${objects} PARENT_SCOPE)
endfunction()

function(add_darling_swift_library module)
	cmake_parse_arguments(SWIFTLIB "FRAMEWORK;PRIVATE_FRAMEWORK;NO_LIBRARY_EVOLUTION" "INSTALL_NAME" "SOURCES;FLAGS;MODULES;WEAK_MODULES;OBJECTS;LINK_FLAGS;NATIVE_SOURCES;NATIVE_FLAGS;LIBRARIES" ${ARGN})

	if (NOT SWIFT_TOOLCHAIN_FOUND)
		message(FATAL_ERROR "add_darling_swift_library(${module}) needs the Swift toolchain")
	endif()
	if (NOT BUILD_TARGET_64BIT)
		return()
	endif()
	# Without SOURCES the library is linked from OBJECTS alone, those of add_darling_swift_object().
	if (NOT SWIFTLIB_SOURCES AND NOT SWIFTLIB_OBJECTS)
		message(FATAL_ERROR "add_darling_swift_library(${module}): no SOURCES and no OBJECTS")
	endif()
	if (NOT DARLING_SWIFT_STDLIB_MODULES OR NOT DARLING_SWIFT_RUNTIME_DIR)
		message(FATAL_ERROR "DARLING_SWIFT_STDLIB_MODULES and DARLING_SWIFT_RUNTIME_DIR must be set")
	endif()

	_darling_swift_resource_dir(resource_dir)
	file(MAKE_DIRECTORY "${DARLING_SWIFT_MODULE_CACHE}")

	set(module_libs)
	foreach(dep IN LISTS SWIFTLIB_MODULES)
		# Modules from add_darling_swift_object have no dylib of their own.
		if (TARGET swift${dep})
			list(APPEND module_libs "swift${dep}")
		endif()
	endforeach()

	set(sources)
	foreach(src IN LISTS SWIFTLIB_SOURCES)
		get_filename_component(src "${src}" ABSOLUTE)
		list(APPEND sources "${src}")
	endforeach()

	# Library evolution matches Apple's overlays, so binaries built against the macOS SDK use the same access
	# patterns. The platform-neutral SwiftStdlib availability names are what the overlay sources use for the
	# stdlib's release versions.
	# NO_LIBRARY_EVOLUTION is for a library built from open-source code whose symbols must match a non-resilient build
	# (no dispatch thunks, enum case or class metadata-base symbols).
	set(evolution_flags -enable-library-evolution)
	if (SWIFTLIB_NO_LIBRARY_EVOLUTION)
		set(evolution_flags)
	endif()
	# A library in /usr/lib/swift is force-loaded by its clients, which the module's "swift<Module>" autolink entry
	# resolves. A framework has no such library to autolink, so a force-load reference to it cannot be resolved: its
	# clients link the framework itself, as on macOS.
	set(force_load_flags -autolink-force-load)
	if (SWIFTLIB_FRAMEWORK OR SWIFTLIB_PRIVATE_FRAMEWORK)
		set(force_load_flags)
	endif()
	_darling_swift_archs(swift_archs)
	set(compile_archs)
	if (SWIFTLIB_SOURCES)
		set(compile_archs ${swift_archs})
	endif()
	foreach(arch IN LISTS compile_archs)
		_darling_swift_cpu_flags(cpu_flags ${arch})
		set(module_dir "${DARLING_SWIFT_MODULE_DIR}/${arch}")
		file(MAKE_DIRECTORY "${module_dir}")
		set(module_deps)
		foreach(dep IN LISTS SWIFTLIB_MODULES SWIFTLIB_WEAK_MODULES)
			list(APPEND module_deps "${module_dir}/${dep}.swiftmodule")
		endforeach()
		_darling_swift_compile("${module}.${arch}" objects_${arch}
			OBJECT "${CMAKE_CURRENT_BINARY_DIR}/swift${module}.${arch}.swift.o"
			MODULE "${module_dir}/${module}.swiftmodule" SOURCES ${sources} DEPENDS ${module_deps}
			COMMON
				-target "${arch}-apple-macosx${DARLING_SWIFT_DEPLOYMENT_TARGET}"
				-sdk "${DARLING_SWIFT_SDK}" -resource-dir "${resource_dir}"
				-I "${module_dir}" -I "${DARLING_SWIFT_STDLIB_MODULES}"
				-module-cache-path "${DARLING_SWIFT_MODULE_CACHE}"
				-swift-version 5 -module-name "${module}" -module-link-name "swift${module}" ${force_load_flags}
				${evolution_flags} -parse-as-library -O
				-define-availability "SwiftStdlib 5.7:macOS 13.0"
				${DARLING_SWIFT_SDK_SUBFRAMEWORKS}
				${cpu_flags}
				${SWIFTLIB_FLAGS}
			COMMENT "Compiling the Swift overlay ${module} for ${arch}")
		set_source_files_properties(${objects_${arch}} PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
	endforeach()
	set(objects)
	if (SWIFTLIB_SOURCES)
		_darling_swift_fat_objects("swift${module}" objects objects ${swift_archs})
		set_source_files_properties(${objects} PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
	else()
		set_source_files_properties(${SWIFTLIB_OBJECTS} PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
	endif()

	if (SWIFTLIB_PRIVATE_FRAMEWORK)
		set(SWIFTLIB_FRAMEWORK TRUE)
		set(framework_path "/System/Library/PrivateFrameworks/${module}.framework")
	elseif (SWIFTLIB_FRAMEWORK)
		set(framework_path "/System/Library/Frameworks/${module}.framework")
	endif()
	if (SWIFTLIB_INSTALL_NAME)
		set(DYLIB_INSTALL_NAME "${SWIFTLIB_INSTALL_NAME}")
	elseif (SWIFTLIB_FRAMEWORK)
		set(DYLIB_INSTALL_NAME "${framework_path}/Versions/A/${module}")
	else()
		set(DYLIB_INSTALL_NAME "/usr/lib/swift/libswift${module}.dylib")
	endif()
	set(DARLING_LIB_ARCHS ${swift_archs})

	add_darling_library(swift${module} SHARED ${objects} ${SWIFTLIB_OBJECTS} ${SWIFTLIB_NATIVE_SOURCES})
	if (SWIFTLIB_LINK_FLAGS)
		list(JOIN SWIFTLIB_LINK_FLAGS " " extra_link_flags)
		set_property(TARGET swift${module} APPEND_STRING PROPERTY LINK_FLAGS " ${extra_link_flags}")
	endif()
	if (SWIFTLIB_NATIVE_SOURCES AND SWIFTLIB_NATIVE_FLAGS)
		list(JOIN SWIFTLIB_NATIVE_FLAGS " " native_flags)
		set_source_files_properties(${SWIFTLIB_NATIVE_SOURCES} PROPERTIES COMPILE_FLAGS "${native_flags}")
	endif()
	set_target_properties(swift${module} PROPERTIES
		LINKER_LANGUAGE C
		OUTPUT_NAME "swift${module}"
	)
	if (SWIFTLIB_FRAMEWORK)
		set(framework_dir "${CMAKE_CURRENT_BINARY_DIR}/${module}.framework/Versions/A")
		set_target_properties(swift${module} PROPERTIES
			OUTPUT_NAME "${module}"
			PREFIX ""
			SUFFIX ""
			LIBRARY_OUTPUT_DIRECTORY "${framework_dir}"
			RUNTIME_OUTPUT_DIRECTORY "${framework_dir}"
		)
		add_custom_command(TARGET swift${module} POST_BUILD
			COMMAND "${CMAKE_COMMAND}" -E create_symlink "${module}.framework/Versions/A/${module}"
				"${CMAKE_CURRENT_BINARY_DIR}/libswift${module}.dylib"
			VERBATIM)
	endif()
	# The overlays are built for the macOS version they compile against: libswiftCoreFoundation hides CGFloat's
	# old CoreGraphics-mangled symbols from clients that target macOS before 12, and Darling's default deployment
	# target is older than that.
	set_property(TARGET swift${module} APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET}")
	# The objects' autolink entries name the runtime and the overlays this one imports. The build directories come
	# first: the source directory keeps x86_64-only prebuilt libraries of overlays that are now built from source
	# (Metal, CoreMedia, Observation, ...), and an autolinked -lswiftMetal that found the prebuilt left the arm64
	# slice without __swift_FORCE_LOAD_$_swiftMetal.
	set_property(TARGET swift${module} APPEND_STRING PROPERTY LINK_FLAGS
		" -Wl,-L,\"${CMAKE_CURRENT_BINARY_DIR}\" -Wl,-L,\"${CMAKE_BINARY_DIR}/src/external/swift\" -Wl,-L,\"${DARLING_SWIFT_RUNTIME_DIR}\"")
	target_link_libraries(swift${module} system objc "${DARLING_SWIFT_RUNTIME_DIR}/libswiftCore.dylib"
		${module_libs} ${SWIFTLIB_LIBRARIES})
	foreach(dep IN LISTS SWIFTLIB_MODULES SWIFTLIB_WEAK_MODULES)
		if (TARGET swift${dep})
			add_dependencies(swift${module} swift${dep})
		endif()
	endforeach()
	# The weak dependencies are found by ld64's -weak-l through the -L directory above (the module's autolink entry
	# names the same library, which stays weak).
	foreach(dep IN LISTS SWIFTLIB_WEAK_MODULES)
		set_property(TARGET swift${module} APPEND_STRING PROPERTY LINK_FLAGS " -Wl,-weak-lswift${dep}")
	endforeach()
	if (SWIFTLIB_FRAMEWORK)
		set(framework_root "libexec/darling${framework_path}")
		if (DYLIB_INSTALL_NAME MATCHES "^(/.+\\.framework)/Versions/A/${module}$")
			set(framework_root "libexec/darling${CMAKE_MATCH_1}")
		endif()
		install(TARGETS swift${module} DESTINATION "${framework_root}/Versions/A")
		InstallSymlink(A "${CMAKE_INSTALL_PREFIX}/${framework_root}/Versions/Current")
		InstallSymlink("Versions/Current/${module}" "${CMAKE_INSTALL_PREFIX}/${framework_root}/${module}")
	else()
		install(TARGETS swift${module} DESTINATION libexec/darling/usr/lib/swift)
	endif()
endfunction()

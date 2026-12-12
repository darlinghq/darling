# Builds a Darling library whose implementation is written in bybylang (a Nim-based DSL).
#
# On configure the two tools are installed, without root, into DARLING_BYBYLANG_ROOT: Nim from
# nim-lang.org and bybylang from its git repository. The installer is idempotent, so a second
# configure finds them and downloads nothing, and nothing is fetched when the option is off.
#
#   cmake -DDARLING_BYBYLANG=ON ...     # install the tools and build the bybylang components
#
# A bybylang program becomes a Darling shared library in three steps:
#
#   1. bybylang emits the Nim it generates (--emit-nim). It also compiles that Nim with the host
#      toolchain, which fails for a program that names Darwin-only APIs, so only the emitted file
#      is used and the compilation result is not what is checked.
#   2. Nim turns it into C for the Darwin target (--compileOnly --os:macosx): Nim's own code
#      generation, without running a C compiler of its own.
#   3. Darling's toolchain compiles that C and links the library, exactly as for a C source.
#
# The Nim runtime and bybylang's Metal backend are part of what a bybylang program compiles to, so
# each such library links Darling's Metal and MetalPerformanceShaders and carries a Nim runtime:
# expect a few megabytes, not a few kilobytes. That is why a bybylang implementation is a variant
# next to the C one, not a replacement.
#
# The generated C is produced at configure time: its file names come from Nim's nimcache, so the
# list has to exist before the target is declared.

option(DARLING_BYBYLANG "Install Nim and bybylang, and build the bybylang components" ON)
set(DARLING_BYBYLANG_ROOT "${CMAKE_BINARY_DIR}/bybylang-tools" CACHE PATH
	"Where Nim and bybylang are installed")

if (NOT DARLING_BYBYLANG)
	message(STATUS "bybylang: off, only the C implementations are built")
	return()
endif ()

set(_byby_script "${CMAKE_SOURCE_DIR}/tools/bybylang/bootstrap-nim-bybylang.sh")
if (NOT EXISTS "${_byby_script}")
	message(WARNING "bybylang: ${_byby_script} is missing, only the C implementations are built")
	set(DARLING_BYBYLANG OFF)
	return()
endif ()

# Installs what is missing, so that a plain build has the tools.
execute_process(
	COMMAND "${_byby_script}" "${DARLING_BYBYLANG_ROOT}"
	RESULT_VARIABLE _byby_result
	OUTPUT_VARIABLE _byby_output
	ERROR_VARIABLE _byby_output)
if (NOT _byby_result EQUAL 0)
	message(WARNING
		"bybylang: installing Nim and bybylang failed, so only the C implementations are built.\n"
		"${_byby_output}")
	set(DARLING_BYBYLANG OFF)
	return()
endif ()

file(GLOB _byby_nim_dirs "${DARLING_BYBYLANG_ROOT}/nim-*")
if (_byby_nim_dirs)
	list(GET _byby_nim_dirs 0 _byby_nim_dir)
endif ()
set(DARLING_NIM "${_byby_nim_dir}/bin/nim" CACHE FILEPATH "The Nim the build uses")
set(DARLING_BYBYLANG_COMPILER "${DARLING_BYBYLANG_ROOT}/bybylang/bybylang" CACHE FILEPATH
	"The bybylang compiler the build uses")

if (NOT EXISTS "${DARLING_NIM}" OR NOT EXISTS "${DARLING_BYBYLANG_COMPILER}")
	message(WARNING "bybylang: the tools are not where the installer put them, only the C implementations are built")
	set(DARLING_BYBYLANG OFF)
	return()
endif ()

set(DARLING_BYBYLANG_SOURCE_DIR "${DARLING_BYBYLANG_ROOT}/bybylang")
set(DARLING_NIM_LIB_DIR "${_byby_nim_dir}/lib")
message(STATUS "bybylang: ${DARLING_BYBYLANG_COMPILER}, Nim ${DARLING_NIM}")

# Everything the generated C and the Metal shim resolve their includes through.
set(_byby_include_opts "")
set(DARLING_BYBYLANG_INCLUDES
	"${DARLING_NIM_LIB_DIR}"
	"${DARLING_BYBYLANG_SOURCE_DIR}/backends/cpu"
	"${DARLING_BYBYLANG_SOURCE_DIR}/backends/metal"
	# the Metal backend's shim includes MetalPerformanceShaders, and Foundation's headers reach
	# Apple events through CoreServices
	"${CMAKE_SOURCE_DIR}/src/external/metal/include"
	"${CMAKE_SOURCE_DIR}/src/frameworks/CoreServices/include")
foreach (_byby_inc IN LISTS DARLING_BYBYLANG_INCLUDES)
	list(APPEND _byby_include_opts "-I" "${_byby_inc}")
endforeach ()

# darling_bybylang_library(<name>
#     SOURCE <file.bybylang>
#     [INSTALL_NAME <install path>]
#     [LIBRARIES <targets and files>]
#     [INSTALL <dir>])
#
# Builds <name> from a bybylang program and installs it into the image under <dir>.
macro(darling_bybylang_library name)
	cmake_parse_arguments(_b "" "SOURCE;INSTALL;INSTALL_NAME" "LIBRARIES" ${ARGN})
	if (NOT _b_SOURCE)
		message(FATAL_ERROR "darling_bybylang_library(${name}): SOURCE is required")
	endif ()

	get_filename_component(_stem "${_b_SOURCE}" NAME_WE)
	set(_gen "${CMAKE_CURRENT_BINARY_DIR}/bybylang-${name}")
	set(_emitted "${_gen}/${_stem}.nim")
	set(_cachedir "${_gen}/nimcache")

	# 1. bybylang -> Nim. The compiler also compiles what it emitted, with the host toolchain; a
	#    Darwin-only program fails there, so the emitted file is what is checked.
	file(MAKE_DIRECTORY "${_gen}")
	execute_process(
		COMMAND "${DARLING_BYBYLANG_COMPILER}" "${CMAKE_CURRENT_SOURCE_DIR}/${_b_SOURCE}"
			--lib=${_gen}/${name}-host-check --emit-nim=${_emitted} --quiet
		WORKING_DIRECTORY "${_gen}"
		RESULT_VARIABLE _byby_emit_result
		OUTPUT_QUIET ERROR_QUIET)
	if (NOT EXISTS "${_emitted}")
		message(FATAL_ERROR
			"bybylang: ${_b_SOURCE} did not produce ${_emitted} (compiler exit ${_byby_emit_result})")
	endif ()

	# 2. Nim -> C for the Darwin target.
	execute_process(
		COMMAND "${DARLING_NIM}" c --hints:off --warnings:off --compileOnly
			--app:lib --noMain --os:macosx --cpu:amd64
			--nimcache:${_cachedir}
			--path:${DARLING_BYBYLANG_SOURCE_DIR}
			--path:${DARLING_BYBYLANG_SOURCE_DIR}/backends/cpu
			--passC:-I${DARLING_BYBYLANG_SOURCE_DIR}/backends/metal
			-o:${_gen}/${name} "${_emitted}"
		WORKING_DIRECTORY "${_gen}"
		RESULT_VARIABLE _byby_nim_result
		OUTPUT_VARIABLE _byby_nim_output
		ERROR_VARIABLE _byby_nim_output)
	if (NOT _byby_nim_result EQUAL 0)
		message(FATAL_ERROR "bybylang: Nim could not generate C for ${_b_SOURCE}:\n${_byby_nim_output}")
	endif ()

	file(GLOB _byby_c "${_cachedir}/*.c")
	if (NOT _byby_c)
		message(FATAL_ERROR "bybylang: Nim generated no C for ${_b_SOURCE}")
	endif ()

	# 3. The Metal backend's Objective-C shim, for the 64-bit slice only: it declares ivars on an
	#    @implementation, which the fragile i386 Objective-C ABI does not allow.
	set(_shim_obj "${_gen}/metal-shim-x86_64.o")
	execute_process(
		COMMAND "${CMAKE_C_COMPILER}" -x objective-c -target x86_64-apple-darwin20
			-isysroot "${CMAKE_SOURCE_DIR}/${DARLING_SDK_RELATIVE_PATH}"
			-Wno-nullability-completeness -Wno-deprecated-declarations -Wno-availability
			-Wno-expansion-to-defined -Wno-elaborated-enum-base -Wno-undef-prefix
			-I "${CMAKE_SOURCE_DIR}/src/frameworks/CoreServices/include"
			-I "${CMAKE_SOURCE_DIR}/framework-include"
			-I "${DARLING_BYBYLANG_SOURCE_DIR}/backends/metal"
			-c "${DARLING_BYBYLANG_SOURCE_DIR}/backends/metal/metal_shim.m"
			-o "${_shim_obj}"
		RESULT_VARIABLE _byby_shim_result
		OUTPUT_VARIABLE _byby_shim_output
		ERROR_VARIABLE _byby_shim_output)
	if (NOT _byby_shim_result EQUAL 0)
		message(FATAL_ERROR "bybylang: the Metal shim did not compile:\n${_byby_shim_output}")
	endif ()
	set_source_files_properties("${_shim_obj}" PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)

	# 4. The generated C, compiled for the Darwin target and linked by the tree's own toolchain.
	#
	# One slice only: the C is what Nim generated for x86_64, and the shim uses the non-fragile
	# Objective-C ABI (ivars on an @implementation) that the fragile i386 ABI does not have. That
	# is why this does not go through add_darling_library(), which builds every configured slice.
	set(_ld64 "${CMAKE_BINARY_DIR}/src/external/cctools-port/cctools/ld64/src/${APPLE_TARGET_TRIPLET_PRIMARY}-ld")
	set(_sdk "${CMAKE_SOURCE_DIR}/${DARLING_SDK_RELATIVE_PATH}")
	set(_byby_objs "")
	set(_byby_index 0)
	foreach (_byby_c_file IN LISTS _byby_c)
		get_filename_component(_byby_c_name "${_byby_c_file}" NAME_WE)
		# Nim's file names are mangled paths and two of them can share a stem once the extension
		# is gone, so the object is named after the index as well.
		math(EXPR _byby_index "${_byby_index} + 1")
		set(_byby_o "${_gen}/obj/${_byby_index}-${_byby_c_name}.o")
		add_custom_command(
			OUTPUT "${_byby_o}"
			COMMAND "${CMAKE_COMMAND}" -E make_directory "${_gen}/obj"
			COMMAND "${CMAKE_C_COMPILER}" -target x86_64-apple-darwin20 -isysroot "${_sdk}"
				-Wno-nullability-completeness -Wno-deprecated-declarations -Wno-availability
				-Wno-expansion-to-defined -Wno-elaborated-enum-base -Wno-undef-prefix
				-I "${_cachedir}" ${_byby_include_opts}
				-c "${_byby_c_file}" -o "${_byby_o}"
			DEPENDS "${_byby_c_file}" "${_emitted}"
			COMMENT "bybylang: ${_byby_c_name}.c")
		list(APPEND _byby_objs "${_byby_o}")
	endforeach ()

	set(_byby_install_name "/usr/lib/lib${name}.dylib")
	if (_b_INSTALL_NAME)
		set(_byby_install_name "${_b_INSTALL_NAME}")
	endif ()

	add_library(${name} SHARED ${_byby_objs} "${_shim_obj}")
	# The inputs are objects the rules above produce, so no source names the language.
	set_target_properties(${name} PROPERTIES
		SUFFIX ".dylib"
		PREFIX "lib"
		NO_SONAME TRUE
		LINKER_LANGUAGE C)
	set_property(TARGET ${name} APPEND_STRING PROPERTY
		LINK_FLAGS " ${CMAKE_SHARED_LINKER_FLAGS} -nostdlib")
	set_property(TARGET ${name} APPEND_STRING PROPERTY
		LINK_FLAGS " -Wl,-dylib_install_name,${_byby_install_name} ")
	set_property(TARGET ${name} APPEND_STRING PROPERTY
		LINK_FLAGS " -Wl,-compatibility_version,1.0.0 -Wl,-current_version,1.0.0 ")
	use_ld64(${name})
	target_link_libraries(${name} ${_b_LIBRARIES})

	if (_b_INSTALL)
		install(TARGETS ${name} DESTINATION "${_b_INSTALL}")
	endif ()
endmacro()
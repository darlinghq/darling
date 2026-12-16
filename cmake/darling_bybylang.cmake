include(CMakeParseArguments)
include(ExternalProject)

set(DARLING_NIM_EXECUTABLE "" CACHE FILEPATH "Use this Nim compiler to build BybyLang")
option(DARLING_AUTO_DOWNLOAD_NIM "Download a pinned Nim compiler when no suitable host Nim is installed" ON)

function(_darling_bybylang_find_nim out_executable out_bin_dir out_bootstrap_target)
	if (DARLING_NIM_EXECUTABLE)
		set(_nim "${DARLING_NIM_EXECUTABLE}")
	else()
		find_program(_nim NAMES nim)
	endif()

	set(_nim_version "")
	if (_nim)
		execute_process(COMMAND "${_nim}" --version
			OUTPUT_VARIABLE _nim_version_output
			ERROR_VARIABLE _nim_version_error
			RESULT_VARIABLE _nim_version_result
			OUTPUT_STRIP_TRAILING_WHITESPACE)
		if (_nim_version_result EQUAL 0 AND _nim_version_output MATCHES "Nim Compiler Version ([0-9]+\\.[0-9]+\\.[0-9]+)")
			set(_nim_version "${CMAKE_MATCH_1}")
		endif()
	endif()

	if (_nim_version AND NOT _nim_version VERSION_LESS "2.0.0")
		get_filename_component(_nim_bin_dir "${_nim}" DIRECTORY)
		set(${out_executable} "${_nim}" PARENT_SCOPE)
		set(${out_bin_dir} "${_nim_bin_dir}" PARENT_SCOPE)
		set(${out_bootstrap_target} "" PARENT_SCOPE)
		return()
	endif()

	if (DARLING_NIM_EXECUTABLE)
		message(FATAL_ERROR "DARLING_NIM_EXECUTABLE must point to Nim 2.0.0 or newer")
	endif()
	if (NOT DARLING_AUTO_DOWNLOAD_NIM)
		message(FATAL_ERROR "BybyLang requires Nim 2.0.0 or newer. Install Nim or enable DARLING_AUTO_DOWNLOAD_NIM.")
	endif()
	if (NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
		message(FATAL_ERROR "The Darling Network build needs a Linux host Nim compiler; install Nim 2.0.0+ or build on Linux")
	endif()

	if (CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$")
		set(_nim_archive_arch "x64")
		set(_nim_archive_hash "0ee5b16e81852a956d4fddb4aa44b5958c645c992132fa43be45f489573ee325")
	elseif (CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
		set(_nim_archive_arch "arm64")
		set(_nim_archive_hash "58e86d84e679d003ec04320b2411cd10aefd942132f9eaf6c583012b22be3595")
	else()
		message(FATAL_ERROR "Automatic Nim bootstrap supports Linux x86_64 and arm64 hosts")
	endif()

	set(_nim_version "2.4.2")
	set(_nim_release "2026-11-13-version-2-4-b27dcb4f70883978e984e427cc24b64eeb7c875f")
	set(_nim_root "${CMAKE_BINARY_DIR}/_tools/nim-${_nim_version}")
	set(_nim_executable "${_nim_root}/bin/nim")
	set(_nim_target "darling_nim_2_4_2_bootstrap")
	if (NOT TARGET ${_nim_target})
		ExternalProject_Add(${_nim_target}
			PREFIX "${CMAKE_BINARY_DIR}/_deps/nim-${_nim_version}"
			URL "https://github.com/nim-lang/nightlies/releases/download/${_nim_release}/nim-${_nim_version}-linux_${_nim_archive_arch}.tar.xz"
			URL_HASH "SHA256=${_nim_archive_hash}"
			CONFIGURE_COMMAND ""
			BUILD_COMMAND ""
			INSTALL_COMMAND "${CMAKE_COMMAND}"
				"-DNIM_SOURCE_DIR=<SOURCE_DIR>"
				"-DNIM_INSTALL_DIR=${_nim_root}"
				-P "${CMAKE_SOURCE_DIR}/cmake/install-nim-bootstrap.cmake"
			BUILD_BYPRODUCTS "${_nim_executable}"
		)
	endif()

	set(${out_executable} "${_nim_executable}" PARENT_SCOPE)
	set(${out_bin_dir} "${_nim_root}/bin" PARENT_SCOPE)
	set(${out_bootstrap_target} "${_nim_target}" PARENT_SCOPE)
endfunction()

function(darling_bybylang_add_object out_object out_target)
	cmake_parse_arguments(BYBYLANG "" "ROOT;SOURCE" "" ${ARGN})
	if (NOT BYBYLANG_ROOT OR NOT BYBYLANG_SOURCE)
		message(FATAL_ERROR "darling_bybylang_add_object requires ROOT and SOURCE")
	endif()

	set(_nim_arches ${DARLING_ARCHS})

	set(_objects "")
	if (_nim_arches)
		_darling_bybylang_find_nim(_nim_executable _nim_bin_dir _nim_bootstrap_target)
		set(_bybylang_root "${BYBYLANG_ROOT}")
		set(_compiler_dir "${CMAKE_CURRENT_BINARY_DIR}/bybylang-tool")
		set(_compiler "${_compiler_dir}/bybylang")
		file(GLOB_RECURSE _bybylang_sources CONFIGURE_DEPENDS
			"${_bybylang_root}/*.nim"
			"${_bybylang_root}/*.c"
			"${_bybylang_root}/*.h"
			"${_bybylang_root}/*.m"
			"${_bybylang_root}/*.inc"
			"${_bybylang_root}/*.metal"
			"${_bybylang_root}/*.comp"
			"${_bybylang_root}/*.glsl"
		)
		list(FILTER _bybylang_sources EXCLUDE REGEX "/tests/")
		list(FILTER _bybylang_sources EXCLUDE REGEX "/demo/")
		add_custom_command(OUTPUT "${_compiler}"
			COMMAND "${CMAKE_COMMAND}" -E make_directory "${_compiler_dir}"
			COMMAND "${_nim_executable}" c -d:release --hints:off --colors:off
				"--nimcache:${_compiler_dir}/nimcache"
				"--out:${_compiler}" bybylang.nim
			DEPENDS ${_bybylang_sources}
			WORKING_DIRECTORY "${_bybylang_root}"
			VERBATIM
		)
		add_custom_target(darling_bybylang_compiler DEPENDS "${_compiler}")
		if (_nim_bootstrap_target)
			add_dependencies(darling_bybylang_compiler ${_nim_bootstrap_target})
		endif()

		foreach (_arch IN LISTS _nim_arches)
			if (_arch STREQUAL "i386")
				set(_nim_cpu "i386")
			elseif (_arch STREQUAL "x86_64")
				set(_nim_cpu "amd64")
			elseif (_arch STREQUAL "arm64")
				set(_nim_cpu "arm64")
			else()
				message(FATAL_ERROR "BybyLang target objects support i386, x86_64 and arm64, not '${_arch}'")
			endif()
			set(_object "${CMAKE_CURRENT_BINARY_DIR}/bybylang-endpoint-${_arch}.o")
			set(_cache "${CMAKE_CURRENT_BINARY_DIR}/bybylang-cache-${_arch}")
			set(_cctools "${CMAKE_BINARY_DIR}/src/external/cctools-port/cctools/misc")
			set(_sdk "${CMAKE_SOURCE_DIR}/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk")
			set(_pass_c "${CMAKE_C_FLAGS} -arch ${_arch} -B ${_cctools} -isysroot ${_sdk}")
			set(_deployment_target_flag "")
			if (CMAKE_OSX_DEPLOYMENT_TARGET)
				set(_deployment_target_flag "-mmacosx-version-min=${CMAKE_OSX_DEPLOYMENT_TARGET}")
			endif()
			set(_pass_l "${CMAKE_SHARED_LINKER_FLAGS} ${CMAKE_EXE_LINKER_FLAGS} ${_deployment_target_flag} -B ${_cctools} -isysroot ${_sdk}")
			set(_nim_flags "--path:'${_bybylang_root}' --os:macosx --cpu:${_nim_cpu} --cc:clang --clang.exe:'${CMAKE_C_COMPILER}' --clang.linkerexe:'${CMAKE_C_COMPILER}' --passC:'${_pass_c}'")
			add_custom_command(OUTPUT "${_object}"
				COMMAND "${CMAKE_COMMAND}" -E make_directory "${_cache}"
				COMMAND "${CMAKE_COMMAND}" -E env
					"PATH=${_nim_bin_dir}:$ENV{PATH}"
					"BYBYLANG_NIM_FLAGS=${_nim_flags}"
					"BYBYLANG_NIM_LINK_FLAGS=${_pass_l}"
					"BYBYLANG_NIMCACHE=${_cache}"
					"${_compiler}" "${BYBYLANG_SOURCE}"
					--no-bybylang-runtime "--obj=${_object}" --quiet
				DEPENDS darling_bybylang_compiler "${BYBYLANG_SOURCE}"
				VERBATIM
			)
			list(APPEND _objects "${_object}")
		endforeach()
	endif()

	if (NOT _objects)
		message(FATAL_ERROR "No Darling architecture is enabled for the BybyLang endpoint object")
	endif()
	list(LENGTH _objects _object_count)
	if (_object_count GREATER 1)
		set(_fat_object "${CMAKE_CURRENT_BINARY_DIR}/bybylang-endpoint.o")
		add_custom_command(OUTPUT "${_fat_object}"
			COMMAND "$<TARGET_FILE:lipo>" -create ${_objects} -output "${_fat_object}"
			DEPENDS ${_objects} lipo
			VERBATIM
		)
		set(_final_object "${_fat_object}")
	else()
		list(GET _objects 0 _final_object)
	endif()

	set_source_files_properties("${_final_object}" PROPERTIES GENERATED TRUE EXTERNAL_OBJECT TRUE)
	add_custom_target(darling_bybylang_endpoint_object DEPENDS "${_final_object}")
	if (TARGET darling_bybylang_compiler)
		add_dependencies(darling_bybylang_endpoint_object darling_bybylang_compiler)
	endif()
	set(${out_object} "${_final_object}" PARENT_SCOPE)
	set(${out_target} darling_bybylang_endpoint_object PARENT_SCOPE)
endfunction()

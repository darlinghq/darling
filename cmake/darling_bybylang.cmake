include(CMakeParseArguments)

# The bybylang compiler is C: src/external/bybylang/bybylang.c, an ordinary host executable
# built the way src/buildtools builds its generators. Nothing is downloaded and no extra
# toolchain is needed — the build requires no Nim at all. The compiler carries the MIT licence
# of the BybyLang project; see src/external/bybylang/VENDOR.md for where it comes from.
set(DARLING_BYBYLANG_SOURCE_DIR "${CMAKE_SOURCE_DIR}/src/external/bybylang")
if (NOT EXISTS "${DARLING_BYBYLANG_SOURCE_DIR}/bybylang.c")
	message(FATAL_ERROR
		"bybylang: the compiler source is missing at ${DARLING_BYBYLANG_SOURCE_DIR}/bybylang.c.")
endif ()

# The compiler itself: a host executable, built at build time and never installed.
add_executable(bybylang-compiler "${DARLING_BYBYLANG_SOURCE_DIR}/bybylang.c")

# darling_bybylang_add_object(<object_var> <target_var>
#     ROOT <directory holding bybylang.c>
#     SOURCE <file.bybylang>)
#
# Produces one object per configured architecture from <file.bybylang> and a target that
# depends on them, for the caller to link into its library. Both the generated C and the
# objects are build rules, so editing the compiler or the source rebuilds them.
function(darling_bybylang_add_object out_object out_target)
	cmake_parse_arguments(BYBYLANG "" "ROOT;SOURCE" "" ${ARGN})
	if (NOT BYBYLANG_ROOT OR NOT BYBYLANG_SOURCE)
		message(FATAL_ERROR "darling_bybylang_add_object requires ROOT and SOURCE")
	endif ()

	set(_arches ${DARLING_ARCHS})
	if (NOT _arches)
		message(FATAL_ERROR "No Darling architecture is enabled for the BybyLang endpoint object")
	endif ()

	get_filename_component(_stem "${BYBYLANG_SOURCE}" NAME_WE)
	set(_gen "${CMAKE_CURRENT_BINARY_DIR}/bybylang-endpoint")
	set(_gen_c "${_gen}/${_stem}.c")

	# 1. bybylang -> C, as a build rule: it re-runs when the compiler or the source changes.
	add_custom_command(OUTPUT "${_gen_c}"
		COMMAND "${CMAKE_COMMAND}" -E make_directory "${_gen}"
		COMMAND $<TARGET_FILE:bybylang-compiler> "${BYBYLANG_SOURCE}" -o "${_gen_c}"
		DEPENDS bybylang-compiler "${BYBYLANG_SOURCE}"
		COMMENT "bybylang: ${BYBYLANG_SOURCE}"
		VERBATIM
	)

	# 2. The generated C, compiled for the Darwin target, one object per architecture.
	set(_sdk "${CMAKE_SOURCE_DIR}/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk")
	set(_libc_includes
		"-I${CMAKE_SOURCE_DIR}/src/external/libc/include"
		"-I${CMAKE_SOURCE_DIR}/src/external/libc/generated/private-include"
		"-I${CMAKE_SOURCE_DIR}/src/external/libc/generated/derived")
	set(_objects "")
	foreach (_arch IN LISTS _arches)
		if (_arch STREQUAL "i386")
			set(_triple "i386-apple-darwin20")
		elseif (_arch STREQUAL "x86_64")
			set(_triple "x86_64-apple-darwin20")
		elseif (_arch STREQUAL "arm64")
			set(_triple "arm64-apple-darwin20")
		else()
			message(FATAL_ERROR "BybyLang target objects support i386, x86_64 and arm64, not '${_arch}'")
		endif ()
		set(_object "${CMAKE_CURRENT_BINARY_DIR}/bybylang-endpoint-${_arch}.o")
		add_custom_command(OUTPUT "${_object}"
			COMMAND "${CMAKE_COMMAND}" -E make_directory "${_gen}/obj"
			COMMAND "${CMAKE_C_COMPILER}" ${CMAKE_C_FLAGS} -target "${_triple}" -isysroot "${_sdk}"
				${_libc_includes}
				-c "${_gen_c}" -o "${_object}"
			DEPENDS "${_gen_c}"
			COMMENT "bybylang: ${_stem}.c (${_arch})"
			VERBATIM
		)
		list(APPEND _objects "${_object}")
	endforeach ()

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
	endif ()

	set_source_files_properties("${_final_object}" PROPERTIES GENERATED TRUE EXTERNAL_OBJECT TRUE)
	add_custom_target(darling_bybylang_endpoint_object DEPENDS "${_final_object}")
	set(${out_object} "${_final_object}" PARENT_SCOPE)
	set(${out_target} darling_bybylang_endpoint_object PARENT_SCOPE)
endfunction()

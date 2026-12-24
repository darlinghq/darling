# Every MIG output depends on this file, so changing how stubs are generated regenerates them.
set(MIG_CMAKE_FILE "${CMAKE_CURRENT_LIST_FILE}")

# Ninja needs the depfile target spelled as the output is: CMake rewrites the depfile (absent before CMake 3.20)
if (POLICY CMP0116)
	cmake_policy(SET CMP0116 NEW)
endif ()

function(mig defFileName)
        set(MIG_EXECUTABLE "${CMAKE_BINARY_DIR}/build-mig")

        if (NOT MIG_USER_SOURCE_SUFFIX)
                set (MIG_USER_SOURCE_SUFFIX "User.c")
        endif (NOT MIG_USER_SOURCE_SUFFIX)
        if (NOT MIG_USER_HEADER_SUFFIX)
                set (MIG_USER_HEADER_SUFFIX ".h")
        endif (NOT MIG_USER_HEADER_SUFFIX)
        if (NOT MIG_SERVER_SOURCE_SUFFIX)
                set (MIG_SERVER_SOURCE_SUFFIX "Server.c")
        endif (NOT MIG_SERVER_SOURCE_SUFFIX)
        if (NOT MIG_SERVER_HEADER_SUFFIX)
                set (MIG_SERVER_HEADER_SUFFIX "Server.h")
        endif (NOT MIG_SERVER_HEADER_SUFFIX)
        if (NOT MIG_XTRACE_SUFFIX)
                set (MIG_XTRACE_SUFFIX "XtraceMig.c")
        endif (NOT MIG_XTRACE_SUFFIX)

        get_directory_property(DirDefs DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} COMPILE_DEFINITIONS)
        get_directory_property(InclDirs DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} INCLUDE_DIRECTORIES)

        set(MIG_FLAGS "")
        foreach (def ${DirDefs})
                list(APPEND MIG_FLAGS "-D${def}")
        endforeach()
        foreach (dir ${InclDirs})
                list(APPEND MIG_FLAGS "-I${dir}")
        endforeach()

        # message(STATUS "MIG flags: ${MIG_FLAGS}")

        string(REPLACE ".defs" "" relativeName "${defFileName}")
        get_filename_component(bareName "${relativeName}" NAME)
        get_filename_component(dirName "${relativeName}" DIRECTORY)

	if (NOT MIG_MULTIARCH)
		set(MIG_MULTIARCH_NO_SUFFIX 1)
		if (NOT MIG_ARCH)
			set(MIG_MULTIARCH "${APPLE_ARCH_PRIMARY}")
		else()
			set(MIG_MULTIARCH "${MIG_ARCH}")
		endif()
	endif()

	# TODO: Add support for multi-triplet targets
	set(MIG_TARGET_TRIPLET_PRIMARY "${APPLE_TARGET_TRIPLET_PRIMARY}")

	foreach(MIG_ARCH ${MIG_MULTIARCH})
		if (MIG_ARCH STREQUAL "ppc")
			# The host clang has no PowerPC target and takes no -arch ppc: the 32-bit PowerPC interfaces are
			# preprocessed by the GCC of the ppc toolchain, which needs no target option. The stubs convert the
			# data of a message in the other byte order (-n; compiled with __NDR_convert__=1)
			set(MIG_TARGET_ARGS -cc ${DARLING_PPC_GCC} -n)
			set(MIG_CPP_COMPILER ${DARLING_PPC_GCC})
			set(MIG_CPP_ARCH_ARGS)
		else()
			set(MIG_TARGET_TRIPLET_PRIMARY "${APPLE_TARGET_TRIPLET_PRIMARY}")
			set(MIG_TARGET_ARGS -target ${MIG_TARGET_TRIPLET_PRIMARY})
			# MIG_CHECK_NDR: the stubs convert the data of a message in the other byte order (when compiled
			# with __NDR_convert__=1), for the servers that big-endian (ppc) tasks reach
			if (MIG_CHECK_NDR)
				list(APPEND MIG_TARGET_ARGS -n)
			endif()
			set(MIG_CPP_COMPILER ${CMAKE_C_COMPILER})
			set(MIG_CPP_ARCH_ARGS -arch ${MIG_ARCH} -target ${MIG_TARGET_TRIPLET_PRIMARY})
		endif()
		if (MIG_MULTIARCH_NO_SUFFIX)
			set(MIG_ARCH_SUFFIX "")
		else()
			set(MIG_ARCH_SUFFIX "-${MIG_ARCH}-")
		endif()

		# A .defs file is often a stub that #includes another one (libsyscall/mach/*.defs include
		# osfmk/mach/*.defs), so a second preprocessor run, with the same flags as the one in mig.sh,
		# lists every included file in a depfile. The user source is the first output, so it names the rule.
		set(MIG_USER_SOURCE ${CMAKE_CURRENT_BINARY_DIR}/${relativeName}${MIG_ARCH_SUFFIX}${MIG_USER_SOURCE_SUFFIX})
		get_filename_component(MIG_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/${defFileName}" DIRECTORY)
		set(MIG_DEPFILE_ARGS "")
		if (CMAKE_VERSION VERSION_GREATER_EQUAL 3.20 OR CMAKE_GENERATOR MATCHES "Ninja")
			set(MIG_DEPFILE_ARGS DEPFILE ${MIG_USER_SOURCE}.d)
		endif()

		# MIG writes into a directory of its own, and only the files that changed are copied to the outputs. A new
		# migcom, or a change to an included .defs file that does not change these stubs, then leaves them and
		# everything compiled from them alone (ninja looks at the timestamps of a custom command's outputs again).
		set(MIG_OUT_DIR ${CMAKE_CURRENT_BINARY_DIR}/${dirName})
		get_filename_component(MIG_OUT_NAME "${relativeName}" NAME)
		set(MIG_TMP_DIR ${CMAKE_CURRENT_BINARY_DIR}/mig.tmp/${relativeName}${MIG_ARCH_SUFFIX})
		set(MIG_OUTPUTS "")
		set(MIG_TMP_OUTPUTS "")
		set(MIG_COPY_COMMANDS "")
		foreach(suffix ${MIG_USER_SOURCE_SUFFIX} ${MIG_USER_HEADER_SUFFIX} ${MIG_SERVER_SOURCE_SUFFIX} ${MIG_SERVER_HEADER_SUFFIX}
				${MIG_XTRACE_SUFFIX})
			set(name ${MIG_OUT_NAME}${MIG_ARCH_SUFFIX}${suffix})
			list(APPEND MIG_OUTPUTS ${MIG_OUT_DIR}/${name})
			list(APPEND MIG_TMP_OUTPUTS ${MIG_TMP_DIR}/${name})
			list(APPEND MIG_COPY_COMMANDS COMMAND ${CMAKE_COMMAND} -E copy_if_different ${MIG_TMP_DIR}/${name} ${MIG_OUT_DIR}/${name})
		endforeach()
		list(GET MIG_TMP_OUTPUTS 0 MIG_TMP_USER_SOURCE)
		list(GET MIG_TMP_OUTPUTS 1 MIG_TMP_USER_HEADER)
		list(GET MIG_TMP_OUTPUTS 2 MIG_TMP_SERVER_SOURCE)
		list(GET MIG_TMP_OUTPUTS 3 MIG_TMP_SERVER_HEADER)
		list(GET MIG_TMP_OUTPUTS 4 MIG_TMP_XTRACE)

		add_custom_command(OUTPUT
			${MIG_OUTPUTS}
			COMMAND
				${CMAKE_COMMAND} -E make_directory ${MIG_OUT_DIR} ${MIG_TMP_DIR}
			COMMAND
				# a file MIG did not write this time would otherwise be copied again from an earlier run
				${CMAKE_COMMAND} -E remove ${MIG_TMP_OUTPUTS}
			COMMAND
				${MIG_EXECUTABLE}
				-arch ${MIG_ARCH}
				${MIG_TARGET_ARGS}
				${ARGN}
				-user ${MIG_TMP_USER_SOURCE}
				-header ${MIG_TMP_USER_HEADER}
				-server ${MIG_TMP_SERVER_SOURCE}
				-sheader ${MIG_TMP_SERVER_HEADER}
				-xtracemig ${MIG_TMP_XTRACE}
				${MIG_FLAGS}
				${CMAKE_CURRENT_SOURCE_DIR}/${defFileName}
			COMMAND
				${MIG_CPP_COMPILER} -x c -M -MQ ${MIG_USER_SOURCE} -MF ${MIG_USER_SOURCE}.d
				${MIG_CPP_ARCH_ARGS} -D__MACH30__
				${MIG_FLAGS} -I ${MIG_SOURCE_DIR}
				${CMAKE_CURRENT_SOURCE_DIR}/${defFileName}
			COMMAND
				# MIG writes no xtrace file for some definitions: an empty one stands in, so that the output
				# exists and the command does not run on every build
				${CMAKE_COMMAND} -E touch ${MIG_TMP_XTRACE}
			${MIG_COPY_COMMANDS}
			DEPENDS
				migexe migcom ${CMAKE_CURRENT_SOURCE_DIR}/${defFileName} ${MIG_CMAKE_FILE}
			${MIG_DEPFILE_ARGS}
		)

		# The ppc sources of the directory include these headers, and a build of the ppc slices alone has nothing that makes them
		# (_darling_ppc_compile makes a target of them)
		if (DARLING_PPC AND NOT MIG_ARCH STREQUAL "ppc")
			set_property(DIRECTORY APPEND PROPERTY DARLING_MIG_PLAIN_HEADERS
				${CMAKE_CURRENT_BINARY_DIR}/${relativeName}${MIG_ARCH_SUFFIX}${MIG_USER_HEADER_SUFFIX}
				${CMAKE_CURRENT_BINARY_DIR}/${relativeName}${MIG_ARCH_SUFFIX}${MIG_SERVER_HEADER_SUFFIX})
		endif ()

		# The stubs generated with NDR checks convert the data only when built with __NDR_convert__=1
		set(MIG_NDR_SOURCES ${MIG_USER_SOURCE} ${CMAKE_CURRENT_BINARY_DIR}/${relativeName}${MIG_ARCH_SUFFIX}${MIG_SERVER_SOURCE_SUFFIX})
		if (MIG_ARCH STREQUAL "ppc")
			set_property(SOURCE ${MIG_NDR_SOURCES} APPEND_STRING PROPERTY PPC_COMPILE_FLAGS " -D__NDR_convert__=1")
		elseif (MIG_CHECK_NDR)
			set_property(SOURCE ${MIG_NDR_SOURCES} APPEND PROPERTY COMPILE_DEFINITIONS __NDR_convert__=1)
		endif ()

		if (NOT TARGET ${bareName}_xtrace_mig AND NOT MIG_NO_XTRACE)
			add_darling_library(${bareName}_xtrace_mig ${CMAKE_CURRENT_BINARY_DIR}/${relativeName}${MIG_ARCH_SUFFIX}${MIG_XTRACE_SUFFIX})
			target_compile_options(${bareName}_xtrace_mig PRIVATE
				"-I" "${CMAKE_SOURCE_DIR}/src/xtrace/include"
				"-Wno-extern-initializer")
			install(TARGETS ${bareName}_xtrace_mig DESTINATION "libexec/darling/usr/lib/darling/xtrace-mig/")
		endif (NOT TARGET ${bareName}_xtrace_mig AND NOT MIG_NO_XTRACE)
	endforeach()
endfunction(mig)

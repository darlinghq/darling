# DARLING_HOST_XNU: the configure of a macOS build machine whose XNU kernel runs the result, so far up to
# libsystem_kernel. It reuses cmake/ and the submodules' own lists; the Linux side of Darling is not added.
if (NOT CMAKE_HOST_APPLE)
	message(FATAL_ERROR "DARLING_HOST_XNU needs a macOS build machine")
endif()
# for file(CHMOD) and COMMAND_ERROR_IS_FATAL
if (CMAKE_VERSION VERSION_LESS 3.19)
	message(FATAL_ERROR "DARLING_HOST_XNU needs CMake 3.19 or newer")
endif()

# 13.0 has mach_msg2_trap, the only way libsystem_kernel sends (XNU osfmk/kern/syscall_sw.c: slot 47 is kern_invalid in
# xnu-8020, the kernel of macOS 12, and the trap in xnu-8792)
set(CMAKE_OSX_DEPLOYMENT_TARGET 13.0 CACHE STRING "The version of macOS we're simulating")
# The Mach-O rules are those of the Linux build: CMake's Apple rules would add -arch and the Xcode SDK by themselves
set(CMAKE_SYSTEM_NAME Linux)
project(darling C ASM)
set(CMAKE_CROSSCOMPILING TRUE)
if (NOT CMAKE_SYSTEM_PROCESSOR)
	set(CMAKE_SYSTEM_PROCESSOR ${CMAKE_HOST_SYSTEM_PROCESSOR})
endif()

set(DARLING_ARCHS "${CMAKE_HOST_SYSTEM_PROCESSOR}" CACHE STRING
	"Architectures of the Mach-O slices to build, a list of x86_64 and arm64")
foreach (arch IN LISTS DARLING_ARCHS)
	if (NOT arch MATCHES "^(x86_64|arm64)$")
		message(FATAL_ERROR "DARLING_HOST_XNU builds x86_64 and arm64 only, not '${arch}'")
	endif()
endforeach()
if (DARLING_PPC)
	message(FATAL_ERROR "DARLING_HOST_XNU builds x86_64 and arm64 only, turn DARLING_PPC off")
endif()

set(CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")
set(CMAKE_SKIP_RPATH TRUE)
set(DARLING_TOP_DIRECTORY "${CMAKE_SOURCE_DIR}")
set(DARLING_CROSS_BUILD OFF)
set(ADHOC_CODESIGN OFF)
include(architecture)
include(dsym)
include(create_symlink)
include(write_if_different)
include(darling_unit)
generate_architecture()

# As the Linux build: optimised with debug info, assertions kept
if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING
		"Choose the type of build: Debug, Release, RelWithDebInfo or MinSizeRel." FORCE)
endif()
foreach (lang C ASM)
	foreach (config RELEASE RELWITHDEBINFO MINSIZEREL)
		string(REPLACE "-DNDEBUG" "" CMAKE_${lang}_FLAGS_${config} "${CMAKE_${lang}_FLAGS_${config}}")
	endforeach()
endforeach()
string(APPEND CMAKE_C_FLAGS " -Wno-nullability-completeness -Wno-deprecated-declarations -Wno-availability -Wno-expansion-to-defined -Wno-elaborated-enum-base -Wno-undef-prefix -Wno-error=implicit-function-declaration -Wno-error=implicit-int -Wno-error=int-conversion -Wno-error=incompatible-function-pointer-types")
string(APPEND CMAKE_ASM_FLAGS " -Wno-undef-prefix")

# Apple's linker and archive tools, under the paths cmake/*.cmake has for the in-tree cctools
set(_cctools "${CMAKE_BINARY_DIR}/src/external/cctools-port/cctools")
function(_darling_host_tool tool destination)
	execute_process(COMMAND xcrun -f ${tool} OUTPUT_VARIABLE path OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
	# a script, not a link: ranlib chooses what to do by the name it is run as
	file(WRITE "${_cctools}/${destination}" "#!/bin/sh\nexec \"${path}\" \"$@\"\n")
	file(CHMOD "${_cctools}/${destination}" PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)
endfunction()
_darling_host_tool(ld ld64/src/${APPLE_TARGET_TRIPLET_PRIMARY}-ld)
_darling_host_tool(ar ar/${APPLE_TARGET_TRIPLET_PRIMARY}-ar)
_darling_host_tool(ranlib ar/${APPLE_TARGET_TRIPLET_PRIMARY}-ranlib)
_darling_host_tool(lipo misc/lipo)
# the targets the library functions depend on, which cctools would define
foreach (tool ${APPLE_TARGET_TRIPLET_PRIMARY}-ld ${APPLE_TARGET_TRIPLET_PRIMARY}-ar ranlib lipo)
	add_custom_target(${tool})
endforeach()
set(CMAKE_AR "${_cctools}/ar/${APPLE_TARGET_TRIPLET_PRIMARY}-ar")
set(CMAKE_RANLIB "${_cctools}/ar/${APPLE_TARGET_TRIPLET_PRIMARY}-ranlib")

add_definitions(-DDARLING -DDARLING_HOST_XNU)
set(DARLING TRUE)
# the xtrace libraries link against libSystem, which this build does not have yet
set(MIG_NO_XTRACE TRUE CACHE BOOL "" FORCE)
set(DARLING_SDK_RELATIVE_PATH "Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk")
set(DARLING_ROOT_RELATIVE_TO_SDK "../../../../../..")
include_directories("${CMAKE_SOURCE_DIR}/src/include")

# migcom runs during the build: added before the Darwin flags, so it is a program of the build machine
set(DARLING_HOST_MACOS TRUE)
add_subdirectory(src/external/bootstrap_cmds)

unset(CMAKE_C_IMPLICIT_INCLUDE_DIRECTORIES)
# Apple clang finds <stddef.h> in the Xcode SDK, which GetCompilerInclude() would then add: ask for its own headers
execute_process(COMMAND ${CMAKE_C_COMPILER} -print-resource-dir
	OUTPUT_VARIABLE _resource_dir OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
set(COMPILER_INC_PATH "${_resource_dir}/include")
include_directories(SYSTEM ${COMPILER_INC_PATH})

include(mig)
include_directories("${CMAKE_SOURCE_DIR}/basic-headers")
add_definitions(-D__APPLE__ -D__DYNAMIC__ -D__MACH__ -D_DARWIN_C_SOURCE -D_POSIX_C_SOURCE -DDARWIN
	-DTARGET_OS_MAC=1 -DPLATFORM_MacOSX)
include(macho_linker_flags)
# Without the version option Apple clang takes the minimum version of its SDK
foreach (lang C ASM)
	set(CMAKE_${lang}_FLAGS "-target ${APPLE_TARGET_TRIPLET_PRIMARY} ${CMAKE_${lang}_FLAGS} -mmacosx-version-min=${CMAKE_OSX_DEPLOYMENT_TARGET}")
endforeach()
# Apple's ld refuses -flat_namespace for a library that could go into the shared cache
set(CMAKE_SHARED_LINKER_FLAGS "-Wl,-not_for_dyld_shared_cache")
include(darling_lib)
include(darling_static_lib)

file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/${DARLING_SDK_RELATIVE_PATH}/usr/include)
include_directories(
	${CMAKE_SOURCE_DIR}/${DARLING_SDK_RELATIVE_PATH}/usr/include
	${CMAKE_BINARY_DIR}/${DARLING_SDK_RELATIVE_PATH}/usr/include
	${CMAKE_SOURCE_DIR}/framework-include
	${CMAKE_SOURCE_DIR}/framework-private-include)
include_directories(AFTER ${CMAKE_SOURCE_DIR}/src/lib/include)

# src/libsimple builds its Mach-O library when this is set
set(libsimple_linux_added TRUE)
add_subdirectory(src/libsimple "${CMAKE_BINARY_DIR}/src/libsimple-darling")
add_subdirectory(src/external/xnu/darling/src/libsystem_kernel)

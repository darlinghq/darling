project(Accelerate)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "4.0.0")

remove_sdk_framework(Accelerate)

# The ppc slice (opt-in, see cmake/darling_ppc.cmake) of one of the dylibs of vecLib, linked with libSystem and LIBRARIES. Takes the sources, install name and versions of the calling directory.
function(accelerate_ppc_dylib name)
	cmake_parse_arguments(LIB "" "" "SOURCES;INCLUDE_DIRECTORIES;LIBRARIES;LINK_OPTIONS" ${ARGN})
	if (NOT DARLING_PPC)
		return()
	endif ()
	darling_ppc_library(${name}
		SOURCES ${LIB_SOURCES}
		INSTALL_NAME ${DYLIB_INSTALL_NAME}
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		INCLUDE_DIRECTORIES ${LIB_INCLUDE_DIRECTORIES}
		LIBRARIES ${LIB_LIBRARIES} system
		LINK_OPTIONS ${LIB_LINK_OPTIONS}
		STATIC_LIBGCC)
	darling_ppc_merge(${name} ${name})
endfunction()

add_subdirectory(vecLib)
add_subdirectory(vImage)

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(Accelerate
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/Accelerate"
)

add_framework(Accelerate
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/Accelerate.c

    DEPENDENCIES
        system
        vImage
        vecLib
)

# The ppc slice (opt-in, see cmake/darling_ppc.cmake)
if (DARLING_PPC)
	darling_ppc_library(Accelerate
		SOURCES src/Accelerate.c
		OUTPUT_NAME Accelerate
		INSTALL_NAME /System/Library/Frameworks/Accelerate.framework/Versions/A/Accelerate
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		LIBRARIES system
		REEXPORT vImage vecLib)
	darling_ppc_merge(Accelerate Accelerate)
endif ()

reexport(Accelerate vImage ${CMAKE_CURRENT_BINARY_DIR}/vImage/vImage)
reexport(Accelerate vecLib ${CMAKE_CURRENT_BINARY_DIR}/vecLib/vecLib)

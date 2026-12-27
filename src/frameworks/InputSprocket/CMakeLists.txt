project(InputSprocket)

# InputSprocket, the input abstraction of the classic Mac OS for games (the library "InputSprocketLib" of PowerPC programs). It is an API of
# PowerPC programs only: the i386 and x86_64 images are empty, the implementation is the ppc slice (see cmake/darling_ppc.cmake).
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.3.0")

set(FRAMEWORK_VERSION "A")

add_framework(InputSprocket
	FAT
	CURRENT_VERSION
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/dummy.c

	DEPENDENCIES
		system
)

if (DARLING_PPC)
	darling_ppc_library(InputSprocket
		SOURCES
			"${CMAKE_CURRENT_SOURCE_DIR}/src/inputsprocket.c"
		INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/include"
		OUTPUT_NAME InputSprocket
		INSTALL_NAME /System/Library/Frameworks/InputSprocket.framework/Versions/A/InputSprocket
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		LIBRARIES system HIToolbox CoreGraphics CarbonCore
		STATIC_LIBGCC)
	darling_ppc_merge(InputSprocket InputSprocket)
endif ()

project(RAVE)

# QuickDraw 3D RAVE, the 3D rasterization API of the classic Mac OS. It is an API of PowerPC programs only: the
# i386 and x86_64 images are empty, the engine is the ppc slice (see cmake/darling_ppc.cmake).
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.6.0")

set(FRAMEWORK_VERSION "A")

add_framework(RAVE
	FAT
	CURRENT_VERSION
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/dummy.c

	DEPENDENCIES
		system
)

if (DARLING_PPC)
	darling_ppc_library(RAVE
		SOURCES
			"${CMAKE_CURRENT_SOURCE_DIR}/src/rave_engine.c"
			"${CMAKE_CURRENT_SOURCE_DIR}/src/rave_methods.c"
			"${CMAKE_CURRENT_SOURCE_DIR}/src/rave_render.c"
			"${CMAKE_CURRENT_SOURCE_DIR}/src/rave_texture.c"
			"${CMAKE_CURRENT_SOURCE_DIR}/src/rave_present.c"
			"${CMAKE_CURRENT_SOURCE_DIR}/src/rave_gdevice.c"
			"${CMAKE_CURRENT_SOURCE_DIR}/src/rave_notice.c"
		INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/include" "${CMAKE_SOURCE_DIR}/src/frameworks/OpenGL/include"
			"${CMAKE_SOURCE_DIR}/framework-private-include"
		OUTPUT_NAME RAVE
		INSTALL_NAME /System/Library/Frameworks/RAVE.framework/Versions/A/RAVE
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		LIBRARIES system OpenGL CarbonCore ApplicationServices
		STATIC_LIBGCC)
	darling_ppc_merge(RAVE RAVE)
endif ()

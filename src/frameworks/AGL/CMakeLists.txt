project(AGL)

remove_sdk_framework(AGL)

set(DYLIB_COMPAT_VERSION "2.0.0")
set(DYLIB_CURRENT_VERSION "3.3.2")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(AGL
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/AGL"
)

add_framework(AGL
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/AGL.c
        src/GLM.c

    DEPENDENCIES
    	CoreFoundation
    	Carbon
    	OpenGL
    	CoreGraphics
    	ApplicationServices
    	CoreText
        system
)

if (ENABLE_TESTS AND "i386" IN_LIST DARLING_ARCHS)
	add_darling_executable(agl_macro_context_test ARCHS i386 SOURCES
		${CMAKE_SOURCE_DIR}/tests/src/agl_macro_context.c)
	target_link_libraries(agl_macro_context_test AGL OpenGL)
endif()

# The ppc slice (opt-in, see cmake/darling_ppc.cmake): AGL is Mac OS X 10.4 and 10.5 API, on OpenGL and CGL
if (DARLING_PPC)
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(cg_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/cocotron/CoreGraphics/ppc-mirror/coregraphics")
	set(ct_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/cocotron/CoreText/ppc-mirror/coretext")
	set(o2_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/cocotron/Onyx2D/ppc-mirror/onyx2d")
	darling_ppc_library(AGL
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/AGL.c" "${CMAKE_CURRENT_SOURCE_DIR}/src/GLM.c"
		COMPILE_DEPENDS "${cf_ppc_mirror_dir}/corefoundation.stamp" "${cg_ppc_mirror}.stamp" "${ct_ppc_mirror}.stamp"
			"${o2_ppc_mirror}.stamp"
		INCLUDE_DIRECTORIES
			"${cg_ppc_mirror}/include" "${ct_ppc_mirror}/include" "${o2_ppc_mirror}/include"
			"${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
		OUTPUT_NAME AGL
		INSTALL_NAME /System/Library/Frameworks/AGL.framework/Versions/A/AGL
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		LIBRARIES system CoreFoundation Carbon OpenGL CoreGraphics ApplicationServices CoreText
		STATIC_LIBGCC)
	add_dependencies(AGL_ppc cf_ppc_mirror coregraphics_ppc_mirror_target coretext_ppc_mirror_target
		onyx2d_ppc_mirror_target)
	darling_ppc_merge(AGL AGL)
endif ()

project(OpenGL)

remove_sdk_framework(OpenGL)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

include(darling_framework)

find_package(PkgConfig REQUIRED)
pkg_check_modules(PC_EGL egl)

include_directories(${PC_EGL_INCLUDE_DIRS})
include_directories(${CMAKE_SOURCE_DIR}/src/startup/mldr/elfcalls)

generate_sdk_framework(OpenGL
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/OpenGL"
)

add_framework(OpenGL
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        OpenGL.c
        CGLCopyContext.c
        gl_exports.c
        gl_trampolines.c

    DEPENDENCIES
        system
        GL
        GLU
        CoreFoundation
        CoreGraphics
        IOSurface
        IOKit
)

# OpenGL.c loads the native EGL at run time instead of linking it.
add_dependencies(OpenGL EGL)

set_property(TARGET OpenGL APPEND_STRING PROPERTY LINK_FLAGS
    " \"-Wl,-reexport_library,${CMAKE_BINARY_DIR}/src/native/libGL.dylib\" \
    \"-Wl,-reexport_library,${CMAKE_BINARY_DIR}/src/native/libGLU.dylib\" ")
InstallSymlink(Versions/Current/Libraries
			"${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/OpenGL.framework/Libraries")

# Libraries/libGL.dylib. On macOS this library holds the gl* entry points and OpenGL.framework
# re-exports it. Here the entry points that hold the thread's binding of the current context
# before they call the host are in the framework, so the direction is the other way round: this
# library re-exports the framework (the host's libGL is behind a private wrapper,
# /usr/lib/native/libGL.dylib, which the framework re-exports in turn). An application that loads
# libGL.dylib from the Libraries directory and looks functions up there thereby reaches the same
# entry points as one that links the framework. Same install name and versions as before.
set(DYLIB_INSTALL_NAME "/System/Library/Frameworks/OpenGL.framework/Versions/A/Libraries/libGL.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
# On an arm64 host, the framework's arm64 code calls the host's libGL directly, with the Linux AAPCS64 stack layout
# (GL_STACK_S in gl_exports.h). On an x86_64 host, arm64 code reaches libGL through mldr's bridge, which takes the
# Apple layout.
if (CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
	target_compile_definitions(OpenGL PRIVATE DARLING_HOST_GL_AAPCS64=1)
endif ()

add_darling_library(OpenGLLibGL SHARED libGL.c)
set_target_properties(OpenGLLibGL PROPERTIES OUTPUT_NAME GL
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/Libraries")
target_link_libraries(OpenGLLibGL PRIVATE system)
make_fat(OpenGLLibGL)
reexport(OpenGLLibGL OpenGL ${CMAKE_CURRENT_BINARY_DIR}/OpenGL)
install(TARGETS OpenGLLibGL
    DESTINATION libexec/darling/System/Library/Frameworks/OpenGL.framework/Versions/A/Libraries)

# The ppc slice (opt-in, see cmake/darling_ppc.cmake): CGL on the host's EGL, as for the other slices, with the gl*
# entry points that hold the context's binding. They call the host's libGL through the ppc slice of its wrapper, which
# they load at run time; the bridge of mldr converts the calls (byte order, client arrays, mappings). The slice has
# the API of Mac OS X 10.4 and 10.5 only: the gl* functions that 10.5 exported (gen/gl-exports-10.5.txt), and no
# IOSurface (10.6). So it re-exports libGLU, as 10.5's did, but not the host's libGL, whose wrapper exports every gl*
# name of the host. The entry points of gl_trampolines.c (other vendors' extensions and OpenGL ES) are x86 code only.
if (DARLING_PPC)
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	# the host's EGL headers, after the SDK's (their directory can be /usr/include, whose C library headers must not
	# come first)
	find_path(egl_ppc_header_dir EGL/egl.h)
	set(egl_ppc_include_options "")
	if (egl_ppc_header_dir)
		set(egl_ppc_include_options -idirafter "${egl_ppc_header_dir}")
	endif ()
	darling_ppc_library(OpenGL
		SOURCES OpenGL.c CGLCopyContext.c gl_exports.c gl_trampolines.c
		COMPILE_DEPENDS "${cf_ppc_mirror_dir}/corefoundation.stamp"
		INCLUDE_DIRECTORIES "${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
		COMPILE_OPTIONS ${egl_ppc_include_options}
		OUTPUT_NAME OpenGL
		INSTALL_NAME /System/Library/Frameworks/OpenGL.framework/Versions/A/OpenGL
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		REEXPORT GLU
		LIBRARIES system CoreFoundation CoreGraphics IOKit
		STATIC_LIBGCC)
	add_dependencies(OpenGL_ppc cf_ppc_mirror)
	darling_ppc_merge(OpenGL OpenGL)

	darling_ppc_library(OpenGLLibGL
		SOURCES libGL.c
		OUTPUT_NAME libGL.dylib
		INSTALL_NAME /System/Library/Frameworks/OpenGL.framework/Versions/A/Libraries/libGL.dylib
		COMPATIBILITY_VERSION 1.0.0
		CURRENT_VERSION 1.0.0
		REEXPORT OpenGL
		LIBRARIES system)
	darling_ppc_merge(OpenGLLibGL OpenGLLibGL)
endif ()

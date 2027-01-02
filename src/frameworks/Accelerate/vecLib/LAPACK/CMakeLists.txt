project(LAPACK)

set(DYLIB_INSTALL_NAME "/System/Library/Frameworks/Accelerate.framework/Versions/A/Frameworks/vecLib.framework/Versions/A/libLAPACK.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

# The routines are those of the reference LAPACK, in C, that comes with OpenBLAS. They use the BLAS through its public
# names only, as everybody else does.
# the remaining stubs
file(STRINGS src/LAPACK.c stubs REGEX "^void\\* ")
list(TRANSFORM stubs REPLACE "^void\\* ([A-Za-z0-9_]+).*" "\\1")

include(${CMAKE_SOURCE_DIR}/src/external/openblas/darling/sources.cmake)
openblas_lapack_sources(openblas_sources)
openblas_link_interface(link_options link_files LAPACK SYMBOLS ${stubs})

add_darling_library(LAPACK SHARED src/LAPACK.c ${openblas_sources})
make_fat(LAPACK)
string(REPLACE ";" "," link_flags "-Wl;${link_options}")
set_property(TARGET LAPACK APPEND_STRING PROPERTY LINK_FLAGS " \"${link_flags}\"")
set_property(TARGET LAPACK APPEND PROPERTY LINK_DEPENDS ${link_files})
target_link_libraries(LAPACK BLAS system)
InstallSymlink(
	../../System/Library/Frameworks/Accelerate.framework/Versions/A/Frameworks/vecLib.framework/Versions/A/libLAPACK.dylib
	${CMAKE_INSTALL_PREFIX}/libexec/darling/usr/lib/libLAPACK.dylib
)

set_property(TARGET LAPACK PROPERTY DYLIB_INSTALL_NAME ${DYLIB_INSTALL_NAME})
set_property(TARGET LAPACK PROPERTY DYLIB_BUILD_NAME libLAPACK.dylib)
install(TARGETS LAPACK DESTINATION libexec/darling/System/Library/Frameworks/Accelerate.framework/Versions/A/Frameworks/vecLib.framework/Versions/A)
InstallSymlink(
	Versions/A/libLAPACK.dylib
	${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/Accelerate.framework/Versions/A/Frameworks/vecLib.framework/libLAPACK.dylib
)

if (DARLING_PPC)
	accelerate_ppc_dylib(LAPACK
		SOURCES src/LAPACK.c ${openblas_sources}
		LIBRARIES BLAS
		LINK_OPTIONS ${link_options})
endif ()

project(BLAS)

set(DYLIB_INSTALL_NAME "/System/Library/Frameworks/Accelerate.framework/Versions/A/Frameworks/vecLib.framework/Versions/A/libBLAS.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

# The routines are those of OpenBLAS; what Accelerate has beyond them is here
set(sources
	src/BLAS.c
	src/errors.c
	src/extensions.c
	src/threading.c
)
set(symbols
	SetBLASParamErrorProc cblas_xerbla xerbla_ xerbla_array__ lsame_ dcabs1_
	BLASSetThreading BLASGetThreading
	appleblas_sgeadd appleblas_dgeadd
)
foreach (type s d c z)
	list(APPEND symbols catlas_${type}axpby catlas_${type}set)
endforeach ()
# the remaining stubs
file(STRINGS src/BLAS.c stubs REGEX "^void\\* ")
list(TRANSFORM stubs REPLACE "^void\\* ([A-Za-z0-9_]+).*" "\\1")
list(APPEND symbols ${stubs})

set(other_names
	"_xerbla_ _xerbla" "_xerbla_ _XERBLA" "_xerbla_ _XERBLA_" "_xerbla_ _xerbla$NEWLAPACK"
	"_dcabs1_ _dcabs1" "_dcabs1_ _DCABS1" "_dcabs1_ _DCABS1_"
)

include(${CMAKE_SOURCE_DIR}/src/external/openblas/darling/sources.cmake)
openblas_blas_sources(openblas_sources ${DARLING_ARCHS})
openblas_link_interface(link_options link_files BLAS SYMBOLS ${symbols} ALIASES ${other_names})

add_darling_library(BLAS SHARED ${sources} ${openblas_sources})
make_fat(BLAS)
target_include_directories(BLAS BEFORE PRIVATE ${OPENBLAS_INCLUDE_DIRECTORIES})
string(REPLACE ";" "," link_flags "-Wl;${link_options}")
set_property(TARGET BLAS APPEND_STRING PROPERTY LINK_FLAGS " \"${link_flags}\"")
set_property(TARGET BLAS APPEND PROPERTY LINK_DEPENDS ${link_files})
target_link_libraries(BLAS system)
InstallSymlink(
	../../System/Library/Frameworks/Accelerate.framework/Versions/A/Frameworks/vecLib.framework/Versions/A/libBLAS.dylib
	${CMAKE_INSTALL_PREFIX}/libexec/darling/usr/lib/libBLAS.dylib
)

set_property(TARGET BLAS PROPERTY DYLIB_INSTALL_NAME ${DYLIB_INSTALL_NAME})
set_property(TARGET BLAS PROPERTY DYLIB_BUILD_NAME libBLAS.dylib)
install(TARGETS BLAS DESTINATION libexec/darling/System/Library/Frameworks/Accelerate.framework/Versions/A/Frameworks/vecLib.framework/Versions/A)
InstallSymlink(
	Versions/A/libBLAS.dylib
	${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/Accelerate.framework/Versions/A/Frameworks/vecLib.framework/libBLAS.dylib
)

install(FILES ${CMAKE_SOURCE_DIR}/src/external/openblas/LICENSE DESTINATION libexec/darling/usr/share/licenses/darling-openblas)
install(FILES ${CMAKE_SOURCE_DIR}/src/external/openblas/lapack-netlib/LICENSE
	DESTINATION libexec/darling/usr/share/licenses/darling-openblas RENAME LICENSE-LAPACK)

if (DARLING_PPC)
	openblas_blas_sources(openblas_ppc_sources ppc)
	accelerate_ppc_dylib(BLAS
		SOURCES ${sources} ${openblas_ppc_sources}
		INCLUDE_DIRECTORIES ${OPENBLAS_INCLUDE_DIRECTORIES}
		LINK_OPTIONS ${link_options})
endif ()

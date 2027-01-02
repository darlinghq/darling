project(vDSP)

set(DYLIB_INSTALL_NAME "/System/Library/Frameworks/Accelerate.framework/Versions/A/Frameworks/vecLib.framework/Versions/A/libvDSP.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "671.250.4")

add_darling_library(vDSP SHARED
	src/vDSP.c
	src/vector_windows.c
	src/matrix.c
	src/vector_misc.c
	src/complex_vectors.c
	src/integers.c
	src/vector.c
	src/extrema.c
	src/arith.c
	src/reduce.c
	src/conv.c
	src/biquad.c
	src/biquadm.c
	src/convert.c
	src/fft.c
	src/vDSP_legacy.c
)
# Audio code calls these on realtime threads.
target_compile_options(vDSP PRIVATE -O2)
make_fat(vDSP)
target_link_libraries(vDSP system)
install(TARGETS vDSP DESTINATION libexec/darling/usr/lib)

set_property(TARGET vDSP PROPERTY DYLIB_INSTALL_NAME ${DYLIB_INSTALL_NAME})
set_property(TARGET vDSP PROPERTY DYLIB_BUILD_NAME libvDSP.dylib)
install(TARGETS vDSP DESTINATION libexec/darling/System/Library/Frameworks/Accelerate.framework/Versions/A/Frameworks/vecLib.framework/Versions/A)
InstallSymlink(
	Versions/A/libvDSP.dylib
	${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/Accelerate.framework/Versions/A/Frameworks/vecLib.framework/libvDSP.dylib
)

accelerate_ppc_dylib(vDSP
	SOURCES src/vDSP.c src/vector_windows.c src/matrix.c src/vector_misc.c src/complex_vectors.c src/integers.c src/vector.c src/extrema.c src/arith.c src/reduce.c src/conv.c src/biquad.c src/biquadm.c src/convert.c src/fft.c src/vDSP_legacy.c)

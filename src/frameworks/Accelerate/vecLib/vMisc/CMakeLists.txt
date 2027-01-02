project(libvMisc)

set(DYLIB_INSTALL_NAME "/System/Library/Frameworks/Accelerate.framework/Versions/A/Frameworks/vecLib.framework/Versions/A/libvMisc.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "671.250.4")

add_darling_library(vMisc SHARED
    src/libvMisc.c
    src/vforce.c
    src/vfp.c
    src/vinteger.c
    src/vectorOps.c
)
target_compile_options(vMisc PRIVATE -O2)
set_property(TARGET vMisc PROPERTY DYLIB_INSTALL_NAME ${DYLIB_INSTALL_NAME})
set_property(TARGET vMisc PROPERTY DYLIB_BUILD_NAME libvMisc.dylib)
make_fat(vMisc)
target_link_libraries(vMisc system)
install(TARGETS vMisc DESTINATION libexec/darling/System/Library/Frameworks/Accelerate.framework/Versions/A/Frameworks/vecLib.framework/Versions/A)
InstallSymlink(
	Versions/A/libvMisc.dylib
	${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/Accelerate.framework/Versions/A/Frameworks/vecLib.framework/libvMisc.dylib
)

set_source_files_properties(src/vfp.c src/vinteger.c src/vectorOps.c
	PROPERTIES PPC_COMPILE_FLAGS "-maltivec -mabi=altivec")
accelerate_ppc_dylib(vMisc
	SOURCES src/libvMisc.c src/vforce.c src/vfp.c src/vinteger.c src/vectorOps.c)

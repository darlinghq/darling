project(spindump)

set(DYLIB_INSTALL_NAME "/usr/lib/libspindump.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_darling_library(spindump SHARED spindump.c)
make_fat(spindump)
target_link_libraries(spindump system)
install(TARGETS spindump DESTINATION libexec/darling/usr/lib)

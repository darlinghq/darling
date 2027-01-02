project(libmis)

include(darling_lib)

set(DYLIB_INSTALL_NAME "/usr/lib/libmis.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_darling_library(mis SHARED
	src/libmis.c
)
make_fat(mis)
target_link_libraries(mis system CoreFoundation Security)

install(TARGETS mis DESTINATION libexec/darling/usr/lib)

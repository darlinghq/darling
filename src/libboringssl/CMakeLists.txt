project(boringssl)

set(DYLIB_INSTALL_NAME "/usr/lib/libboringssl.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_darling_library(boringssl SHARED
	src/boringssl.c
)
make_fat(boringssl)
target_link_libraries(boringssl system)
install(TARGETS boringssl DESTINATION libexec/darling/usr/lib)

project(tidy)

cmake_minimum_required(VERSION 3.13)
enable_language(C)

# Apple's published source of this library (see PROVENANCE.md). Only the library is built, not the tool.
set(TIDY_SRC ${CMAKE_CURRENT_SOURCE_DIR}/tidy)
if(NOT EXISTS ${TIDY_SRC}/tidy/src/tidylib.c)
	message(FATAL_ERROR "tidy: ${TIDY_SRC}/tidy/src/tidylib.c not found (is the submodule checked out?)")
endif()

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O2 -w -fPIC")

include_directories(${TIDY_SRC}/tidy/include ${TIDY_SRC}/tidy/src)

# The build number is part of tidyReleaseDate() and of the generator line in the output; this is the one of macOS 26.7.3.
add_definitions(-DNDEBUG -DTIDY_APPLE_CHANGES=1 -DTIDY_APPLE_BUILD_NUMBER=13694 "-DTIDY_APPLE_BUILD_NUMBER_STR=\"13694\"")

# CFILES of tidy/build/gmake/Makefile
set(tidy_sources
	access.c attrs.c istack.c parser.c tags.c entities.c lexer.c pprint.c
	clean.c localize.c config.c alloc.c attrask.c attrdict.c attrget.c
	buffio.c fileio.c streamio.c tagask.c tmbstr.c utf8.c tidylib.c mappedio.c
)
list(TRANSFORM tidy_sources PREPEND ${TIDY_SRC}/tidy/src/)

set(DYLIB_INSTALL_NAME "/usr/lib/libtidy.A.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_darling_library(tidy SHARED ${tidy_sources})
make_fat(tidy)
target_link_libraries(tidy system)
target_link_options(tidy PRIVATE -Wl,-exported_symbols_list,${TIDY_SRC}/libtidy.exp)
set_target_properties(tidy PROPERTIES OUTPUT_NAME "tidy.A")

InstallSymlink("libtidy.A.dylib" "${CMAKE_INSTALL_PREFIX}/libexec/darling/usr/lib/libtidy.dylib")

install(TARGETS tidy DESTINATION libexec/darling/usr/lib)

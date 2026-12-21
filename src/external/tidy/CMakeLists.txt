project(tidy)

cmake_minimum_required(VERSION 3.13)
enable_language(C)

# Upstream htacg/tidy-html5 history is the submodule src/external/tidy/tidy (fork:
# cristim/darling-tidy-html5, W3C-style licence, see PROVENANCE.md). The library being replaced
# predates tidy-html5 5.0: it exports the tidyNodeIs*/tidyAttrIs*/tidyAttrGet* accessors that 5.0
# removed and none of the 5.x message and allocator API, so the pin is the first commit of the
# imported history (release date constant "16 November 2011" in src/version.h). Only the
# library is built, not the console app.
set(TIDY_SRC ${CMAKE_CURRENT_SOURCE_DIR}/tidy)
if(NOT EXISTS ${TIDY_SRC}/src/tidylib.c)
	message(FATAL_ERROR "tidy: ${TIDY_SRC}/src/tidylib.c not found (is the submodule checked out?)")
endif()

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O2 -w -fPIC")

include_directories(${TIDY_SRC}/include ${TIDY_SRC}/src)

# Same list as upstream build/gmake/Makefile (CFILES) at the pinned commit.
set(tidy_sources
	access.c attrs.c istack.c parser.c tags.c entities.c lexer.c pprint.c
	clean.c localize.c config.c alloc.c attrask.c attrdict.c attrget.c
	buffio.c fileio.c streamio.c tagask.c tmbstr.c utf8.c tidylib.c mappedio.c
)
list(TRANSFORM tidy_sources PREPEND ${TIDY_SRC}/src/)

set(DYLIB_INSTALL_NAME "/usr/lib/libtidy.A.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_darling_library(tidy SHARED ${tidy_sources})
make_fat(tidy)
target_link_libraries(tidy system)
# Export exactly the names of the library being replaced: upstream's internal prvTidy* helpers and
# a few later API additions are not part of it.
target_link_options(tidy PRIVATE -Wl,-exported_symbols_list,${CMAKE_CURRENT_SOURCE_DIR}/tests/libtidy.A.exports)
set_target_properties(tidy PROPERTIES OUTPUT_NAME "tidy.A")

InstallSymlink("libtidy.A.dylib" "${CMAKE_INSTALL_PREFIX}/libexec/darling/usr/lib/libtidy.dylib")

install(TARGETS tidy DESTINATION libexec/darling/usr/lib)

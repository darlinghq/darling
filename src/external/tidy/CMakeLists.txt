project(tidy)

cmake_minimum_required(VERSION 3.13)
enable_language(C)

# Upstream htacg/tidy-html5 (W3C-style licence, see PROVENANCE.md) is the submodule
# src/external/tidy/tidy (fork: cristim/darling-tidy-html5). Only the library is built, not
# the console app. Version and release date come from upstream's version.txt, so a pin
# bump needs no edit here.
set(TIDY_SRC ${CMAKE_CURRENT_SOURCE_DIR}/tidy)

file(READ ${TIDY_SRC}/version.txt tidy_version_txt)
string(STRIP "${tidy_version_txt}" tidy_version_txt)
string(REGEX REPLACE "^([^\r\n]*)[\r\n]+(.*)$" "\\1" TIDY_VERSION "${tidy_version_txt}")
string(REGEX REPLACE "^([^\r\n]*)[\r\n]+(.*)$" "\\2" TIDY_DATE "${tidy_version_txt}")
string(REPLACE "." "/" TIDY_DATE "${TIDY_DATE}")
if(NOT TIDY_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$" OR NOT TIDY_DATE MATCHES "^[0-9]+/[0-9]+/[0-9]+$")
	message(FATAL_ERROR "tidy: cannot parse ${TIDY_SRC}/version.txt (is the submodule checked out?)")
endif()

add_compile_definitions(
	LIBTIDY_VERSION="${TIDY_VERSION}"
	RELEASE_DATE="${TIDY_DATE}"
	SUPPORT_LOCALIZATIONS=1
	SUPPORT_CONSOLE_APP=0
	SUPPORT_GETPWNAM=1
)
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O2 -w -fPIC")

include_directories(${TIDY_SRC}/include ${TIDY_SRC}/src)

# Same list as upstream CMakeLists.txt (CFILES) at the pinned tag.
set(tidy_sources
	access.c attrs.c istack.c parser.c tags.c entities.c lexer.c pprint.c
	charsets.c clean.c message.c config.c alloc.c attrdict.c buffio.c
	fileio.c streamio.c tagask.c tmbstr.c utf8.c tidylib.c mappedio.c
	gdoc.c language.c messageobj.c sprtf.c
)
list(TRANSFORM tidy_sources PREPEND ${TIDY_SRC}/src/)

set(DYLIB_INSTALL_NAME "/usr/lib/libtidy.A.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_darling_library(tidy SHARED ${tidy_sources})
make_fat(tidy)
target_link_libraries(tidy system)
set_target_properties(tidy PROPERTIES OUTPUT_NAME "tidy.A")

InstallSymlink("libtidy.A.dylib" "${CMAKE_INSTALL_PREFIX}/libexec/darling/usr/lib/libtidy.dylib")

install(TARGETS tidy DESTINATION libexec/darling/usr/lib)

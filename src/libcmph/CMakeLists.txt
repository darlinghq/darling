# SPDX-License-Identifier: GPL-3.0-or-later
project(libcmph)

# /usr/lib/libcmph.dylib, built from the CMPH sources in src/external/cmph (see PROVENANCE.md).
# The source list is that of upstream's src/Makefile.am.
set(CMPH_DIR ${CMAKE_SOURCE_DIR}/src/external/cmph)

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -nostdinc")

set(cmph_sources
	bdz.c bdz_ph.c bmz.c bmz8.c brz.c buffer_entry.c buffer_manager.c chd.c chd_ph.c chm.c
	cmph.c cmph_benchmark.c cmph_structs.c compressed_rank.c compressed_seq.c fch.c
	fch_buckets.c graph.c hash.c jenkins_hash.c linear_string_map.c miller_rabin.c select.c
	vqueue.c vstack.c
)
list(TRANSFORM cmph_sources PREPEND ${CMPH_DIR}/src/)

set(DYLIB_INSTALL_NAME "/usr/lib/libcmph.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_darling_library(cmph SHARED ${cmph_sources})
# A pointer cut to 32 bits crashes only at run time, so make it a build error
target_compile_options(cmph PRIVATE -O2 -Werror=pointer-to-int-cast -Werror=int-to-pointer-cast)
make_fat(cmph)
target_link_libraries(cmph system)
# Export only the names that macOS's library exports
set_property(TARGET cmph APPEND_STRING PROPERTY
	LINK_FLAGS " -Wl,-exported_symbols_list,${CMAKE_CURRENT_SOURCE_DIR}/libcmph.exp")

install(TARGETS cmph DESTINATION libexec/darling/usr/lib)
install(FILES ${CMPH_DIR}/COPYING ${CMPH_DIR}/LGPL-2
	DESTINATION libexec/darling/usr/share/licenses/cmph)

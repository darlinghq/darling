# SPDX-License-Identifier: GPL-3.0-only
project(CRFSuite)

set(DYLIB_INSTALL_NAME "/usr/lib/libCRFSuite.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_darling_library(CRFSuite SHARED
	src/CRFSuite.c
)
set_target_properties(CRFSuite PROPERTIES OUTPUT_NAME "CRFSuite")
target_compile_options(CRFSuite PRIVATE -fvisibility=hidden)
make_fat(CRFSuite)
target_link_libraries(CRFSuite system)

install(TARGETS CRFSuite DESTINATION libexec/darling/usr/lib)

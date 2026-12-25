# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(libbootpolicy)

set(DYLIB_INSTALL_NAME "/usr/lib/libbootpolicy.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "289.0.1")

# The names come from 64-bit SDK stubs, and the runtime they call is 64-bit only.
set(DARLING_LIB_64BIT_ONLY TRUE)
add_darling_library(bootpolicy SHARED
	src/Functions.c
)
set(DARLING_LIB_64BIT_ONLY FALSE)

install(TARGETS bootpolicy DESTINATION libexec/darling/usr/lib)

target_link_libraries(bootpolicy PRIVATE system darlingstubs)

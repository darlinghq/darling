# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(tailspin)

set(DYLIB_INSTALL_NAME "/usr/lib/libtailspin.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "241.0.0")

set(DARLING_LIB_64BIT_ONLY TRUE)
add_darling_library(tailspin SHARED
	src/tailspin.c
)
target_compile_options(tailspin PRIVATE -fvisibility=hidden)
target_link_libraries(tailspin system CoreFoundation)
install(TARGETS tailspin DESTINATION libexec/darling/usr/lib)

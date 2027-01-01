# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(ParallelCompression)

set(DYLIB_INSTALL_NAME "/usr/lib/libParallelCompression.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(DARLING_LIB_64BIT_ONLY TRUE)
add_darling_library(ParallelCompression SHARED
	src/ParallelCompression.c
)
darling_return_if_skipped(ParallelCompression)
target_compile_options(ParallelCompression PRIVATE -fvisibility=hidden)
target_link_libraries(ParallelCompression system)
install(TARGETS ParallelCompression DESTINATION libexec/darling/usr/lib)

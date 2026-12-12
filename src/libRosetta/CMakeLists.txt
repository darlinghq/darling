# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel

set(DYLIB_INSTALL_NAME "/usr/lib/libRosetta.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_darling_library(Rosetta SHARED rosetta.c)
target_link_libraries(Rosetta system)
make_fat(Rosetta)

install(TARGETS Rosetta DESTINATION libexec/darling/usr/lib)

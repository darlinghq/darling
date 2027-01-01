# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(DisplayWarpSupport)

set(DYLIB_INSTALL_NAME "/usr/lib/libDisplayWarpSupport.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_darling_library(DisplayWarpSupport SHARED
    src/dws_part1.c
    src/dws_part2.c
)
make_fat(DisplayWarpSupport)
target_compile_options(DisplayWarpSupport PRIVATE -fvisibility=hidden)
target_link_libraries(DisplayWarpSupport system)
install(TARGETS DisplayWarpSupport DESTINATION libexec/darling/usr/lib)

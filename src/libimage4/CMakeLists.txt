# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel

include(InstallSymlink)

set(DYLIB_INSTALL_NAME "/usr/lib/libimage4.dylib")
add_darling_library(image4 SHARED chip.c environment.c)
target_link_libraries(image4 system)
make_fat(image4)

install(TARGETS image4 DESTINATION libexec/darling/usr/lib)
InstallSymlink(libimage4.dylib libexec/darling/usr/lib/libimg4.dylib)

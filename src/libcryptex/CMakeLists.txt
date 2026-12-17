# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel

set(DYLIB_INSTALL_NAME "/usr/lib/libcryptex.dylib")
add_darling_library(cryptex SHARED objects.m selection.m manifest.m operations.m)
target_include_directories(cryptex PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../libimage4")
target_compile_options(cryptex PRIVATE -fobjc-arc -fblocks)
target_link_libraries(cryptex Foundation objc system)
make_fat(cryptex)

install(TARGETS cryptex DESTINATION libexec/darling/usr/lib)

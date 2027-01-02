# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel

set(DYLIB_INSTALL_NAME "/usr/lib/libsysdiagnose.dylib")
add_darling_library(sysdiagnose SHARED Libsysdiagnose.m)
target_include_directories(sysdiagnose PRIVATE "${CMAKE_SOURCE_DIR}/src/include")
target_compile_options(sysdiagnose PRIVATE -fobjc-arc -fblocks)
target_link_libraries(sysdiagnose Foundation objc system)
make_fat(sysdiagnose)

install(TARGETS sysdiagnose DESTINATION libexec/darling/usr/lib)

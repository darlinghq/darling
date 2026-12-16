# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel

add_framework(StorageKit
    PRIVATE
    VERSION A
    CURRENT_VERSION
    SOURCES StorageKit.m
    DEPENDENCIES system Foundation DiskArbitration darling-dmg
)
target_include_directories(StorageKit PRIVATE ${CMAKE_SOURCE_DIR}/src/external/darling-dmg/include)
target_compile_options(StorageKit PRIVATE -fobjc-arc)

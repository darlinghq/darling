# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(apfs_boot_mount)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(apfs_boot_mount
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/apfs_boot_mount.c

	DEPENDENCIES
		system
)

target_compile_options(apfs_boot_mount PRIVATE -fvisibility=hidden)

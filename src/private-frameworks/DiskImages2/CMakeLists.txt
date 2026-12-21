# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel

add_framework(DiskImages2
	PRIVATE
	VERSION A
	CURRENT_VERSION
	SOURCES DiskImages2.m
	DEPENDENCIES system Foundation DiskArbitration darling-dmg
)
target_include_directories(DiskImages2 PRIVATE ${CMAKE_SOURCE_DIR}/src/external/darling-dmg/include)
target_compile_options(DiskImages2 PRIVATE -fobjc-arc)

add_darling_executable(mount_apfs mount_apfs.c)
target_include_directories(mount_apfs PRIVATE ${CMAKE_SOURCE_DIR}/src/external/darling-dmg/include)
target_link_libraries(mount_apfs system CoreFoundation DiskArbitration darling-dmg)
install(TARGETS mount_apfs DESTINATION libexec/darling/sbin)

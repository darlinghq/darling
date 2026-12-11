# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel

add_framework(UniversalAccess
	FAT PRIVATE VERSION A CURRENT_VERSION
	SOURCES Cursor.c
	DEPENDENCIES system CoreFoundation
)

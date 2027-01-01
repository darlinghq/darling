# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel

set(UNIVERSALACCESS_SOURCES Cursor.c)
set(UNIVERSALACCESS_DEPS system CoreFoundation)
if (COMPONENT_gui)
	list(APPEND UNIVERSALACCESS_SOURCES UniversalAccessClasses.m)
	list(APPEND UNIVERSALACCESS_DEPS objc Foundation AppKit)
endif()

add_framework(UniversalAccess
	FAT PRIVATE VERSION A CURRENT_VERSION
	SOURCES ${UNIVERSALACCESS_SOURCES}
	DEPENDENCIES ${UNIVERSALACCESS_DEPS}
)

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(AddressBookCore)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(AddressBookCore
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/AddressBookCore.c

	DEPENDENCIES
		system
		AddressBook
)

reexport(AddressBookCore AddressBook ${CMAKE_BINARY_DIR}/src/frameworks/AddressBook/AddressBook)

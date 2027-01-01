# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(ContactsAutocompleteUI)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(ContactsAutocompleteUI
	CURRENT_VERSION
	PRIVATE
	# Find My is a Mac Catalyst application.
	IOSSUPPORT_ALIAS
	VERSION "A"

	SOURCES
		src/ContactsAutocompleteUI.m

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit
)

target_compile_options(ContactsAutocompleteUI PRIVATE -fvisibility=hidden -fno-objc-arc)

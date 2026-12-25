# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Darling Developers

project(CMCaptureDevice)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

add_framework(CMCaptureDevice
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/CMCaptureDevice.c

	DEPENDENCIES
		system
		CoreFoundation
)

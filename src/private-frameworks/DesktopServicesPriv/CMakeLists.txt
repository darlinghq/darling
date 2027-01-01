# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(DesktopServicesPriv)

remove_sdk_framework(DesktopServicesPriv
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1827.2.1")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(DesktopServicesPriv
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/DesktopServicesPriv"
	PRIVATE
)

add_framework(DesktopServicesPriv
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/Classes.m
		src/Data.m
		src/FunctionsA.m
		src/FunctionsB.m

	DEPENDENCIES
		system
		objc
		Foundation
)

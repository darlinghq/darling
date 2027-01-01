# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(iCloudQuotaUI)

remove_sdk_framework(iCloudQuotaUI
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(iCloudQuotaUI
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/iCloudQuotaUI"
	PRIVATE
)

add_framework(iCloudQuotaUI
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/iCloudQuotaUI.m

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit
		AppleAccount

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(iCloudQuotaUI PRIVATE -fno-objc-arc -fvisibility=hidden)
target_include_directories(iCloudQuotaUI PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

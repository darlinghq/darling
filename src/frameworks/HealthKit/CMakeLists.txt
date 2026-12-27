# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(HealthKit)

remove_sdk_framework(HealthKit)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(HealthKit
	VERSION A
	HEADER "include/HealthKit"
)

# HealthKit came to macOS in version 13, so no 32-bit slice is built.
set(DARLING_LIB_64BIT_ONLY TRUE)

set(HealthKit_SOURCES
	src/HKCategorySample.m
	src/HKDefines.m
	src/HKObject.m
	src/HKObjectType.m
	src/HKSample.m
	src/HKTypeIdentifiers.m
)

add_framework(HealthKit
	CURRENT_VERSION
	VERSION A

	SOURCES
		${HealthKit_SOURCES}

	DEPENDENCIES
		system
		objc
		Foundation
)
# For these files only, as in PencilKit.
set_source_files_properties(${HealthKit_SOURCES} PROPERTIES COMPILE_FLAGS "-fobjc-arc")
target_include_directories(HealthKit PRIVATE include)

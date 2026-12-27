# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(BiometricKit)

remove_sdk_framework(BiometricKit
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(BiometricKit
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/BiometricKit"
	PRIVATE
)

add_framework(BiometricKit
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/BiometricKit.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
)

target_compile_options(BiometricKit PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(BiometricKit PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

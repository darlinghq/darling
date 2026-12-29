# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(MobileBluetooth)

remove_sdk_framework(MobileBluetooth
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(MobileBluetooth
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/MobileBluetooth"
	PRIVATE
)

add_framework(MobileBluetooth
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/MobileBluetooth.c

	DEPENDENCIES
		system
)

target_compile_options(MobileBluetooth PRIVATE -std=c11 -fvisibility=hidden)
target_include_directories(MobileBluetooth PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

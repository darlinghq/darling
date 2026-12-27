# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(Hydra)

remove_sdk_framework(Hydra
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "0.0.0")
set(DYLIB_CURRENT_VERSION "0.0.0")
set(FRAMEWORK_VERSION "C")

generate_sdk_framework(Hydra
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/Hydra"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(Hydra
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/Hydra.m

	DEPENDENCIES
		system
		objc
		Foundation
)

target_compile_options(Hydra PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(Hydra PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

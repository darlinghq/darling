# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(VirtualGarage)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(VirtualGarage
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/VirtualGarageClasses.m
		src/VirtualGarage.m

	DEPENDENCIES
		system
		objc
		Foundation
		ProtocolBuffer
)

target_compile_options(VirtualGarage PRIVATE -fvisibility=hidden -fno-objc-arc)

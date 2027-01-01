# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(PhysicsKit)

remove_sdk_framework(PhysicsKit
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "41.4.1")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(PhysicsKit
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/PhysicsKit"
	PRIVATE
)

set(DARLING_LIB_64BIT_ONLY TRUE)
add_framework(PhysicsKit
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/PhysicsKit.mm

	DEPENDENCIES
		system
		objc
		Foundation
		cxx
)

target_compile_options(PhysicsKit PRIVATE -fvisibility=hidden -fno-objc-arc)
target_include_directories(PhysicsKit PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

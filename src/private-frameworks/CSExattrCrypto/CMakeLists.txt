# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(CSExattrCrypto)

remove_sdk_framework(CSExattrCrypto
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "2418.6.3")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CSExattrCrypto
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/CSExattrCrypto"
	PRIVATE
)

add_framework(CSExattrCrypto
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/CSExattrCrypto.c

	DEPENDENCIES
		system
)

target_compile_options(CSExattrCrypto PRIVATE -std=c11 -fvisibility=hidden)
target_include_directories(CSExattrCrypto PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

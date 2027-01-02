# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel

set(DYLIB_INSTALL_NAME "/usr/lib/libAppleArchive.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_darling_library(AppleArchive SHARED
	byte_stream.c
	file_stream.c
	aea_stream.c
	decompression_stream.c
	compression_stream.c
	header.c
	archive_stream.c
	decode_stream.c
	extract_stream.c
	xat.c
)
target_include_directories(AppleArchive PRIVATE include)
target_link_libraries(AppleArchive system compression)
make_fat(AppleArchive)

install(TARGETS AppleArchive DESTINATION libexec/darling/usr/lib)

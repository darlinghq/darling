# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(ChineseTokenizer)

set(DYLIB_INSTALL_NAME "/usr/lib/libChineseTokenizer.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "40.0.0")

add_darling_library(ChineseTokenizer SHARED
	src/ChineseTokenizer.c
)
make_fat(ChineseTokenizer)
set_target_properties(ChineseTokenizer PROPERTIES
	OUTPUT_NAME "ChineseTokenizer"
	LINKER_LANGUAGE C
)
target_compile_options(ChineseTokenizer PRIVATE -std=c11 -fvisibility=hidden)
target_link_libraries(ChineseTokenizer system)
install(TARGETS ChineseTokenizer DESTINATION libexec/darling/usr/lib)

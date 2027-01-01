# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(channel)

set(DYLIB_INSTALL_NAME "/usr/lib/libchannel.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_darling_library(channel SHARED
	src/channel.c
)
make_fat(channel)
set_target_properties(channel PROPERTIES
	OUTPUT_NAME "channel"
	LINKER_LANGUAGE C
)
target_compile_options(channel PRIVATE -std=c11 -fvisibility=hidden)
target_link_libraries(channel system)
install(TARGETS channel DESTINATION libexec/darling/usr/lib)

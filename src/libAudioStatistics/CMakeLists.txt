# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(AudioStatistics)

set(DYLIB_INSTALL_NAME "/usr/lib/libAudioStatistics.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(DARLING_LIB_64BIT_ONLY TRUE)
add_darling_library(AudioStatistics SHARED
	src/AudioStatistics.c
)
darling_return_if_skipped(AudioStatistics)
target_compile_options(AudioStatistics PRIVATE -fvisibility=hidden)
target_link_libraries(AudioStatistics system)
install(TARGETS AudioStatistics DESTINATION libexec/darling/usr/lib)

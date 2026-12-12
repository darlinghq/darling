# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel

set(DYLIB_INSTALL_NAME "/usr/lib/libRosetta.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_darling_library(Rosetta SHARED rosetta.c)
target_link_libraries(Rosetta system)
make_fat(Rosetta)

install(TARGETS Rosetta DESTINATION libexec/darling/usr/lib)

# The same API, written in bybylang. It is a variant next to the C library rather than a
# replacement: it carries the Nim runtime with it, and it is built only when the bybylang option
# is on (see cmake/darling_bybylang.cmake).
if (DARLING_BYBYLANG)
	set(DYLIB_COMPAT_VERSION "1.0.0")
	set(DYLIB_CURRENT_VERSION "1.0.0")
	darling_bybylang_library(RosettaByby
		SOURCE rosetta.bybylang
		INSTALL_NAME "/usr/lib/libRosettaByby.dylib"
		LIBRARIES system Foundation Metal MetalPerformanceShaders
			# the availability check the generated code calls
			clang_rt_osx
		INSTALL libexec/darling/usr/lib)
endif ()

# SPDX-License-Identifier: GPL-3.0-only

project(SMC)

set(DYLIB_INSTALL_NAME "/usr/lib/libSMC.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "38.0.0")

add_darling_library(SMC SHARED
	src/SMC.c
)
set_target_properties(SMC PROPERTIES OUTPUT_NAME "SMC")
target_compile_options(SMC PRIVATE -fvisibility=hidden)
make_fat(SMC)
target_link_libraries(SMC system)
install(TARGETS SMC DESTINATION libexec/darling/usr/lib)

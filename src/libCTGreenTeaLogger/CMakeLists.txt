# SPDX-License-Identifier: GPL-3.0-only
project(CTGreenTeaLogger)

set(DYLIB_INSTALL_NAME "/usr/lib/libCTGreenTeaLogger.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_darling_library(CTGreenTeaLogger SHARED
    src/CTGreenTeaLogger.c
)
make_fat(CTGreenTeaLogger)
set_target_properties(CTGreenTeaLogger PROPERTIES
    OUTPUT_NAME "CTGreenTeaLogger"
    LINKER_LANGUAGE C
)
target_compile_options(CTGreenTeaLogger PRIVATE -fvisibility=hidden)
target_link_libraries(CTGreenTeaLogger system)
install(TARGETS CTGreenTeaLogger DESTINATION libexec/darling/usr/lib)

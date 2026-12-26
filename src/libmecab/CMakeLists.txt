# SPDX-License-Identifier: GPL-3.0-only

project(mecab)

set(DYLIB_INSTALL_NAME "/usr/lib/libmecab.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1019.0.0")

add_darling_library(mecab SHARED
    src/mecab.c
)
set_target_properties(mecab PROPERTIES OUTPUT_NAME "mecab")
target_compile_options(mecab PRIVATE -fvisibility=hidden)
make_fat(mecab)
target_link_libraries(mecab system)
install(TARGETS mecab DESTINATION libexec/darling/usr/lib)

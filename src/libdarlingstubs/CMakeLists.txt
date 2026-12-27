# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers
project(libdarlingstubs)

# The runtime that generated placeholder frameworks call into: it names each called stub once on stderr and, when the
# log is on, counts calls, rate limits them and logs them to /private/var/log/darling-stubs/. 64-bit only, like the placeholders, whose names come from 64-bit SDK stubs.
set(DYLIB_INSTALL_NAME "/usr/lib/darling/libdarlingstubs.dylib")
set(DARLING_LIB_64BIT_ONLY TRUE)
add_darling_library(darlingstubs SHARED stubs.c stubs_objc.m)
set(DARLING_LIB_64BIT_ONLY FALSE)

install(TARGETS darlingstubs DESTINATION libexec/darling/usr/lib/darling)

target_include_directories(darlingstubs PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(darlingstubs PRIVATE system objc)

# SPDX-License-Identifier: GPL-3.0-only

project(libnfshared)

set(DARLING_LIB_64BIT_ONLY TRUE)
set(DYLIB_INSTALL_NAME "/usr/lib/libnfshared.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_darling_library(nfshared SHARED
	src/libnfshared.m
)
darling_use_stub_pch(nfshared src/libnfshared.m)
target_link_libraries(nfshared PRIVATE system objc Foundation CoreFoundation)
install(TARGETS nfshared DESTINATION libexec/darling/usr/lib)

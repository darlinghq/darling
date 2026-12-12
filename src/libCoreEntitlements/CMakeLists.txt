# SPDX-License-Identifier: GPL-3.0-only
project(libCoreEntitlements)

set(DYLIB_INSTALL_NAME "/usr/lib/libCoreEntitlements.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_darling_library(CoreEntitlements SHARED
	core-entitlements.c
	profile.c
	../tools/entitlements/entitlements-der.c
	../tools/entitlements/entitlements-plist.c
)
make_fat(CoreEntitlements)
target_compile_options(CoreEntitlements PRIVATE -fvisibility=hidden)
target_link_libraries(CoreEntitlements system CoreFoundation)
set_target_properties(CoreEntitlements PROPERTIES LINKER_LANGUAGE C)

install(TARGETS CoreEntitlements DESTINATION libexec/darling/usr/lib)

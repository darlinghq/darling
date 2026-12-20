# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

set(DYLIB_INSTALL_NAME "/usr/lib/liboah.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_darling_library(oah SHARED oah.c)
target_link_libraries(oah system)
make_fat(oah)

install(TARGETS oah DESTINATION libexec/darling/usr/lib)

# Guest regression test, run by ctest in a prefix: ctest -R liboah
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(liboah_test "${CMAKE_SOURCE_DIR}/tests/src/liboah.c")
	target_link_libraries(liboah_test oah)
	add_test(NAME liboah COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:liboah_test>)
	set_tests_properties(liboah PROPERTIES TIMEOUT 60)
endif()

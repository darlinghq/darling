# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

set(DYLIB_INSTALL_NAME "/usr/lib/libhvf.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_darling_library(hvf SHARED hvf.c)
target_link_libraries(hvf system)
make_fat(hvf)

install(TARGETS hvf DESTINATION libexec/darling/usr/lib)

# Guest regression test, run by ctest in a prefix: ctest -R libhvf
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(libhvf_test "${CMAKE_SOURCE_DIR}/tests/src/libhvf.c")
	target_link_libraries(libhvf_test hvf)
	add_test(NAME libhvf COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:libhvf_test>)
	set_tests_properties(libhvf PROPERTIES TIMEOUT 60)
endif()

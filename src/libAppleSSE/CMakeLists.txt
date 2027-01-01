# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(libAppleSSE)

include(darling_lib)

set(DYLIB_INSTALL_NAME "/usr/lib/libAppleSSE.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_darling_library(AppleSSE SHARED
	src/applesse.m
)
make_fat(AppleSSE)
target_compile_options(AppleSSE PRIVATE -fblocks -fno-objc-arc)
target_link_libraries(AppleSSE system)
set_target_properties(AppleSSE PROPERTIES LINKER_LANGUAGE C OUTPUT_NAME "AppleSSE")

install(TARGETS AppleSSE DESTINATION libexec/darling/usr/lib)

# Guest regression test, run by ctest in a prefix: ctest -R libAppleSSE
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(libAppleSSE_test "${CMAKE_SOURCE_DIR}/tests/src/libapplesse.c")
	target_compile_options(libAppleSSE_test PRIVATE -fblocks)
	target_link_libraries(libAppleSSE_test AppleSSE)
	add_test(NAME libAppleSSE COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:libAppleSSE_test>)
	set_tests_properties(libAppleSSE PROPERTIES TIMEOUT 60)
endif()

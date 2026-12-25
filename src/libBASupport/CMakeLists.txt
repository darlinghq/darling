# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(libBASupport)

include(darling_lib)

set(DYLIB_INSTALL_NAME "/usr/lib/libBASupport.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_darling_library(BASupport SHARED
	src/BASupport.c
)
make_fat(BASupport)
target_link_libraries(BASupport system CoreFoundation)
set_target_properties(BASupport PROPERTIES LINKER_LANGUAGE C OUTPUT_NAME "BASupport")

install(TARGETS BASupport DESTINATION libexec/darling/usr/lib)

# Guest regression test, run by ctest in a prefix: ctest -R libBASupport
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(libBASupport_test "${CMAKE_SOURCE_DIR}/tests/src/libbasupport.c")
	target_link_libraries(libBASupport_test BASupport)
	add_test(NAME libBASupport COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:libBASupport_test>)
	set_tests_properties(libBASupport PROPERTIES TIMEOUT 60)
endif()

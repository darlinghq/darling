# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel

set(DYLIB_INSTALL_NAME "/usr/lib/libRosetta.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_darling_library(Rosetta SHARED rosetta.c)
target_link_libraries(Rosetta system)
make_fat(Rosetta)

install(TARGETS Rosetta DESTINATION libexec/darling/usr/lib)

# Guest regression test, run by ctest in a prefix: ctest -R libRosetta
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(libRosetta_test "${CMAKE_SOURCE_DIR}/tests/src/librosetta.c")
	target_link_libraries(libRosetta_test Rosetta)
	add_test(NAME libRosetta COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:libRosetta_test>)
	set_tests_properties(libRosetta PROPERTIES TIMEOUT 60)
endif()

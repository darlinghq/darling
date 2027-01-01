# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Darling Developers

# The SDK's libSpatial.tbd lists no exports: the Spatial API in usr/include/Spatial is
# header-inline, and the dylib only has to exist for the images that link it.
set(DYLIB_INSTALL_NAME "/usr/lib/libSpatial.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
add_darling_library(Spatial SHARED libSpatial.c)
target_link_libraries(Spatial system)
make_fat(Spatial)

install(TARGETS Spatial DESTINATION libexec/darling/usr/lib)

# Guest regression test, run by ctest in a prefix: ctest -R libSpatial
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(libSpatial_test "${CMAKE_SOURCE_DIR}/tests/src/libspatial.c")
	target_link_libraries(libSpatial_test system Spatial)
	add_test(NAME libSpatial COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:libSpatial_test>)
	set_tests_properties(libSpatial PROPERTIES TIMEOUT 60)
endif()

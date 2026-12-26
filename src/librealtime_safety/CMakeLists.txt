# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(librealtime_safety)

include(darling_lib)

set(DYLIB_INSTALL_NAME "/usr/lib/librealtime_safety.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_darling_library(realtime_safety SHARED
	src/realtime_safety.c
)
make_fat(realtime_safety)
target_link_libraries(realtime_safety system)
set_target_properties(realtime_safety PROPERTIES LINKER_LANGUAGE C OUTPUT_NAME "realtime_safety")

install(TARGETS realtime_safety DESTINATION libexec/darling/usr/lib)

# Guest regression test, run by ctest in a prefix: ctest -R librealtime_safety
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(librealtime_safety_test "${CMAKE_SOURCE_DIR}/tests/src/librealtime_safety.c")
	target_link_libraries(librealtime_safety_test realtime_safety)
	add_test(NAME librealtime_safety COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:librealtime_safety_test>)
	set_tests_properties(librealtime_safety PROPERTIES TIMEOUT 60)
endif()

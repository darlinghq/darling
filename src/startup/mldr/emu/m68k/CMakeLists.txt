# The 68k engine of the classic Mac OS layer: Moira (MIT, https://github.com/dirkwhoffmann/Moira), a 68000 to 68040
# interpreter, from the submodule src/external/moira (darlinghq/darling-moira, upstream's Moira/ directory), built as a
# static library. Without the submodule checked out the 68k parts are skipped.
# Paths are from this file, not from CMAKE_SOURCE_DIR, so that a small project can build the engine and its tests alone.
get_filename_component(M68K_ROOT ${CMAKE_CURRENT_LIST_DIR}/../../../../.. ABSOLUTE)
set(MOIRA_DIR ${M68K_ROOT}/src/external/moira/Moira)
if (NOT EXISTS ${MOIRA_DIR}/Moira.h)
	message(STATUS "src/external/moira is not checked out (git submodule update --init src/external/moira): "
		"the 68k engine is not built")
	return()
endif()

add_subdirectory(${MOIRA_DIR} ${CMAKE_BINARY_DIR}/src/external/moira EXCLUDE_FROM_ALL)
# Moira needs C++20. It ends up in a shared library, whose users must not see its symbols.
set_target_properties(moira PROPERTIES
	CXX_STANDARD 20
	CXX_STANDARD_REQUIRED ON
	POSITION_INDEPENDENT_CODE ON
	CXX_VISIBILITY_PRESET hidden
	VISIBILITY_INLINES_HIDDEN ON
)
# The guest's memory changes behind the CPU (the host side stores results into it), so Moira's emulation of the 68020 and
# 68030 instruction and data caches, which would serve stale words, is off. The library and the engine share the setting.
# Nothing in the engine disassembles, which saves about 1 MB of tables.
target_compile_definitions(moira PUBLIC MOIRA_EMULATE_ICACHE=false MOIRA_EMULATE_DCACHE=false MOIRA_ENABLE_DASM=false)

# libdarling-m68k.so: the C interface of emu_m68k.h. Only that interface is exported (emu_m68k.map), so that the
# engine's operator new, whose blocks are above 4 GiB, never replaces the process's own.
add_library(darling-m68k SHARED emu_m68k.cpp emu_m68k_alloc.cpp emu_m68k_sane.cpp)
set_target_properties(darling-m68k PROPERTIES
	CXX_STANDARD 20
	CXX_STANDARD_REQUIRED ON
	CXX_VISIBILITY_PRESET hidden
	VISIBILITY_INLINES_HIDDEN ON
	LINK_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/emu_m68k.map
)
target_link_libraries(darling-m68k PRIVATE moira)
target_link_options(darling-m68k PRIVATE -Wl,--no-undefined -Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/emu_m68k.map)

add_executable(mldr_m68k_engine_test ${M68K_ROOT}/tests/mldr/m68k_engine.c)
target_include_directories(mldr_m68k_engine_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
find_package(Threads REQUIRED)
target_link_libraries(mldr_m68k_engine_test PRIVATE darling-m68k Threads::Threads)
add_test(NAME mldr_m68k_engine COMMAND mldr_m68k_engine_test)
set_tests_properties(mldr_m68k_engine PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k>"
	SKIP_RETURN_CODE 77)

add_executable(mldr_m68k_sane_test ${M68K_ROOT}/tests/mldr/m68k_sane.c)
target_include_directories(mldr_m68k_sane_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mldr_m68k_sane_test PRIVATE darling-m68k)
add_test(NAME mldr_m68k_sane COMMAND mldr_m68k_sane_test)
set_tests_properties(mldr_m68k_sane PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k>")

# The trap dispatcher in the stub page (src/frameworks/Carbon/Classic/classic_dispatch.s), run on this engine over an image
# from the classic image builder.
if (TARGET classic_image)
	add_executable(classic_dispatch_test ${M68K_ROOT}/tests/m68k-classic/check_dispatch.c)
	target_include_directories(classic_dispatch_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${M68K_ROOT}/tests/m68k-classic)
	target_compile_options(classic_dispatch_test PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(classic_dispatch_test PRIVATE darling-m68k classic_image)
	add_test(NAME classic_dispatch COMMAND classic_dispatch_test)
	set_tests_properties(classic_dispatch PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k>")

	# The Segment Loader's routines (classic_segload.c) on this engine, through that dispatcher.
	add_executable(classic_segload_test ${M68K_ROOT}/tests/m68k-classic/check_segload.c)
	target_include_directories(classic_segload_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${M68K_ROOT}/tests/m68k-classic)
	target_compile_options(classic_segload_test PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(classic_segload_test PRIVATE darling-m68k classic_image)
	add_test(NAME classic_segload COMMAND classic_segload_test)
	set_tests_properties(classic_segload PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k>")

	add_executable(classic_sane_test ${M68K_ROOT}/tests/m68k-classic/check_sane.c)
	target_include_directories(classic_sane_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${M68K_ROOT}/tests/m68k-classic)
	target_compile_options(classic_sane_test PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(classic_sane_test PRIVATE darling-m68k classic_image)
	add_test(NAME classic_sane COMMAND classic_sane_test)
	set_tests_properties(classic_sane PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k>")
endif()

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

if (CMAKE_VERSION VERSION_GREATER_EQUAL "3.19")
	add_custom_target(mldr_m68k_tests)
	function(_m68k_collect_tests)
		get_property(_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
		foreach(_t IN LISTS _targets)
			get_target_property(_type ${_t} TYPE)
			if (_type MATCHES "^(EXECUTABLE|SHARED_LIBRARY|STATIC_LIBRARY)$")
				add_dependencies(mldr_m68k_tests ${_t})
			endif()
		endforeach()
	endfunction()
	cmake_language(DEFER CALL _m68k_collect_tests)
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
# engine's operator new, whose blocks are above 4 GiB, never replaces the process's own. The CMake target is
# darling-m68k-elf because wrap_elf(darling-m68k ...) in src/native names its Mach-O wrapper target darling-m68k.
add_library(darling-m68k-elf SHARED emu_m68k.cpp emu_m68k_alloc.cpp emu_m68k_trace.cpp emu_m68k_sane.cpp emu_m68k_sane_dec.cpp emu_m68k_sane_elems.cpp)
set_target_properties(darling-m68k-elf PROPERTIES
	OUTPUT_NAME "darling-m68k"
	CXX_STANDARD 20
	CXX_STANDARD_REQUIRED ON
	CXX_VISIBILITY_PRESET hidden
	VISIBILITY_INLINES_HIDDEN ON
	LINK_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/emu_m68k.map
)
# the decimal arithmetic and the financial functions that CarbonCore's fp.h shares (SaneDecimal.h, SaneFinancial.h)
target_include_directories(darling-m68k-elf PRIVATE ${M68K_ROOT}/src/frameworks/CoreServices/src/CarbonCore)
target_link_libraries(darling-m68k-elf PRIVATE moira)
if (APPLE)
	# a host test build on macOS: the names of the version script as Mach-O's linker wants them
	file(STRINGS emu_m68k.map M68K_EXPORTS REGEX "^[ \t]*m68k_[a-z0-9_]+;")
	list(TRANSFORM M68K_EXPORTS REPLACE "^[ \t]*(m68k_[a-z0-9_]+);.*" "_\\1")
	list(JOIN M68K_EXPORTS "\n" M68K_EXPORTS)
	file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/emu_m68k.exports "${M68K_EXPORTS}\n")
	target_link_options(darling-m68k-elf PRIVATE -Wl,-exported_symbols_list,${CMAKE_CURRENT_BINARY_DIR}/emu_m68k.exports)
	set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/emu_m68k.map)
	# Only this host test build (libdarling-m68k.dylib, which the guard tests load) fills the fault guard's buffer with 0xFF before the engine zeroes it: a
	# zeroing that is missing is then seen by every run, and not by the chance of what the stack held. Not the bridged object, not the Linux library.
	# install(TARGETS darling-m68k-elf) is unconditional, so a macOS install would carry this define too; that is harmless, the engine zeroes the buffer right after the fill.
	target_compile_definitions(darling-m68k-elf PRIVATE M68K_TEST_FILL_GUARD)
else()
	target_link_options(darling-m68k-elf PRIVATE -Wl,--no-undefined -Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/emu_m68k.map)
endif()
# next to libdarling-ppc.so. A PowerPC program reaches it through libdarling-m68k.dylib (src/native), whose dlopen of the
# soname finds it there through dlopen_host (src/startup/mldr/elfcalls/dlopen_host.c).
install(TARGETS darling-m68k-elf DESTINATION libexec/darling/lib)
install(FILES ${MOIRA_DIR}/LICENSE ${CMAKE_CURRENT_SOURCE_DIR}/LICENSE-SoftFloat
	DESTINATION libexec/darling/usr/share/licenses/darling-moira)

# The code generator of the 68k JIT: SLJIT (BSD-2-Clause) from the submodule src/external/sljit, built into the library with
# hidden symbols and configured by sljitConfigPre.h. Without the submodule the engine is built without the JIT.
set(SLJIT_DIR ${M68K_ROOT}/src/external/sljit)
# the JIT's instruction families: emu_m68k_jit_<family>.cpp and tests/mldr/m68k_jit_diff_<family>.c
set(M68K_JIT_FAMILIES
	arith
	bitfield
	bits
	branch
	extended
	flow
	logic
	move
	muldiv
	multi
	shift
	sr
)
if (EXISTS ${SLJIT_DIR}/sljit_src/sljitLir.c)
	target_sources(darling-m68k-elf PRIVATE ${SLJIT_DIR}/sljit_src/sljitLir.c emu_m68k_jit.cpp emu_m68k_jit_emit.cpp)
	foreach(family ${M68K_JIT_FAMILIES})
		target_sources(darling-m68k-elf PRIVATE emu_m68k_jit_${family}.cpp)
	endforeach()
	set_target_properties(darling-m68k-elf PROPERTIES C_VISIBILITY_PRESET hidden)
	target_include_directories(darling-m68k-elf PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SLJIT_DIR}/sljit_src)
	target_compile_definitions(darling-m68k-elf PRIVATE SLJIT_HAVE_CONFIG_PRE=1 M68K_JIT=1)
	install(FILES ${SLJIT_DIR}/LICENSE DESTINATION libexec/darling/usr/share/licenses/darling-sljit)
else()
	message(STATUS "src/external/sljit is not checked out (git submodule update --init src/external/sljit): "
		"the 68k engine is built without the JIT")
endif()

# The same test twice more: compiling each block at its first visit, and with the JIT off, so that the interpreter alone
# stays tested. The first fails on a JIT that cannot start; one never made or never compiling is for
# mldr_m68k_jit_diff_* and CI's random blocks to catch.
function(m68k_add_jit_variants test)
	if (NOT EXISTS ${SLJIT_DIR}/sljit_src/sljitLir.c)
		return()
	endif()
	foreach(variant eager off)
		add_test(NAME ${test}_${variant} COMMAND ${ARGN})
		foreach(prop ENVIRONMENT SKIP_RETURN_CODE TIMEOUT PASS_REGULAR_EXPRESSION)
			get_test_property(${test} ${prop} value)
			if (NOT value STREQUAL "NOTFOUND")
				set_property(TEST ${test}_${variant} PROPERTY ${prop} "${value}")
			endif()
		endforeach()
	endforeach()
	set_property(TEST ${test}_eager APPEND PROPERTY ENVIRONMENT DARLING_M68K_JIT=eager)
	set_property(TEST ${test}_off APPEND PROPERTY ENVIRONMENT DARLING_M68K_JIT=0)
	set_property(TEST ${test}_eager PROPERTY FAIL_REGULAR_EXPRESSION "the JIT is off")
endfunction()

add_executable(mldr_m68k_engine_test ${M68K_ROOT}/tests/mldr/m68k_engine.c)
target_include_directories(mldr_m68k_engine_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
# -pthread, not find_package(Threads): see src/libpef/tests/CMakeLists.txt (FindThreads fails under the Darwin target flags).
target_compile_options(mldr_m68k_engine_test PRIVATE -pthread)
target_link_options(mldr_m68k_engine_test PRIVATE -pthread)
target_link_libraries(mldr_m68k_engine_test PRIVATE darling-m68k-elf)
# as for mldr_m68k_jit_diff below
if (EXISTS ${SLJIT_DIR}/sljit_src/sljitLir.c)
	target_compile_definitions(mldr_m68k_engine_test PRIVATE M68K_JIT=1)
endif()
add_test(NAME mldr_m68k_engine COMMAND mldr_m68k_engine_test)
set_tests_properties(mldr_m68k_engine PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>"
	SKIP_RETURN_CODE 77)
m68k_add_jit_variants(mldr_m68k_engine mldr_m68k_engine_test)

# The window mode of the same test (a guest base other than 0, as on macOS arm64), which Linux can run too: a context with a window has no
# JIT and no translated block, whatever DARLING_M68K_JIT says (test_window_has_no_jit), so that a change that gives it one is seen here.
add_executable(mldr_m68k_engine_window_test ${M68K_ROOT}/tests/mldr/m68k_engine.c)
target_include_directories(mldr_m68k_engine_window_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(mldr_m68k_engine_window_test PRIVATE -pthread)
target_link_options(mldr_m68k_engine_window_test PRIVATE -pthread)
target_link_libraries(mldr_m68k_engine_window_test PRIVATE darling-m68k-elf)
target_compile_definitions(mldr_m68k_engine_window_test PRIVATE M68K_TEST_WINDOW=1)
if (EXISTS ${SLJIT_DIR}/sljit_src/sljitLir.c)
	target_compile_definitions(mldr_m68k_engine_window_test PRIVATE M68K_JIT=1)
endif()
add_test(NAME mldr_m68k_engine_window COMMAND mldr_m68k_engine_window_test)
set_tests_properties(mldr_m68k_engine_window PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>"
	SKIP_RETURN_CODE 77 TIMEOUT 120)
m68k_add_jit_variants(mldr_m68k_engine_window mldr_m68k_engine_window_test)

# The paths back from compiled code (a fault in a compiled block, then the jump to pc on the interpreter) are outside every window test: a
# window has no JIT, and nothing can be mapped at low addresses on macOS arm64. So this runs where a guest can be mapped at its own addresses.
if (NOT APPLE AND EXISTS ${SLJIT_DIR}/sljit_src/sljitLir.c)
	add_executable(mldr_m68k_engine_busfault_jit_test ${M68K_ROOT}/tests/mldr/m68k_engine_busfault_jit.c)
	target_include_directories(mldr_m68k_engine_busfault_jit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${M68K_ROOT}/tests/mldr)
	target_compile_definitions(mldr_m68k_engine_busfault_jit_test PRIVATE M68K_JIT=1)
	target_link_libraries(mldr_m68k_engine_busfault_jit_test PRIVATE darling-m68k-elf)
	add_test(NAME mldr_m68k_engine_busfault_jit COMMAND mldr_m68k_engine_busfault_jit_test)
	set_tests_properties(mldr_m68k_engine_busfault_jit PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>"
		SKIP_RETURN_CODE 77 TIMEOUT 180)
	m68k_add_jit_variants(mldr_m68k_engine_busfault_jit mldr_m68k_engine_busfault_jit_test)
endif()

# The reader of the JIT's guest code (m68k_guarded_copy) on Darwin: only an x86_64 process can have the guest at its own addresses (a small
# __PAGEZERO), so this is registered for that case only. Not run while the Rosetta hold lasts.
if (APPLE AND CMAKE_SYSTEM_PROCESSOR STREQUAL "x86_64" AND EXISTS ${SLJIT_DIR}/sljit_src/sljitLir.c)
	add_executable(mldr_m68k_engine_jit_guard_test ${M68K_ROOT}/tests/mldr/m68k_engine_jit_guard.c)
	target_include_directories(mldr_m68k_engine_jit_guard_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	target_compile_definitions(mldr_m68k_engine_jit_guard_test PRIVATE M68K_JIT=1)
	target_link_options(mldr_m68k_engine_jit_guard_test PRIVATE -Wl,-pagezero_size,0x1000)
	target_link_libraries(mldr_m68k_engine_jit_guard_test PRIVATE darling-m68k-elf)
	add_test(NAME mldr_m68k_engine_jit_guard COMMAND mldr_m68k_engine_jit_guard_test)
	set_tests_properties(mldr_m68k_engine_jit_guard PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 180)
	m68k_add_jit_variants(mldr_m68k_engine_jit_guard mldr_m68k_engine_jit_guard_test)
endif()

add_executable(mldr_m68k_sane_test ${M68K_ROOT}/tests/mldr/m68k_sane.c)
target_include_directories(mldr_m68k_sane_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mldr_m68k_sane_test PRIVATE darling-m68k-elf)
add_test(NAME mldr_m68k_sane COMMAND mldr_m68k_sane_test)
set_tests_properties(mldr_m68k_sane PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>")
m68k_add_jit_variants(mldr_m68k_sane mldr_m68k_sane_test)

# FP68K's conversions, class, environment and halts, Elems68K and DecStr68K
add_executable(mldr_m68k_sane_pack_test ${M68K_ROOT}/tests/mldr/m68k_sane_pack.c)
target_include_directories(mldr_m68k_sane_pack_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mldr_m68k_sane_pack_test PRIVATE darling-m68k-elf)
add_test(NAME mldr_m68k_sane_pack COMMAND mldr_m68k_sane_pack_test)
set_tests_properties(mldr_m68k_sane_pack PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>")
m68k_add_jit_variants(mldr_m68k_sane_pack mldr_m68k_sane_pack_test)

# The JIT against the interpreter, on the same guest memory; one entry per mode, so that they run in parallel. Without the
# JIT in the build they are skipped.
add_executable(mldr_m68k_jit_diff_test ${M68K_ROOT}/tests/mldr/m68k_jit_diff.c ${M68K_ROOT}/tests/mldr/m68k_jit_diff_chain.c)
foreach(family ${M68K_JIT_FAMILIES})
	target_sources(mldr_m68k_jit_diff_test PRIVATE ${M68K_ROOT}/tests/mldr/m68k_jit_diff_${family}.c)
endforeach()
target_include_directories(mldr_m68k_jit_diff_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mldr_m68k_jit_diff_test PRIVATE darling-m68k-elf)
# a JIT that is built and then not there is a failure, not a skip
if (EXISTS ${SLJIT_DIR}/sljit_src/sljitLir.c)
	target_compile_definitions(mldr_m68k_jit_diff_test PRIVATE M68K_JIT=1)
endif()
foreach(mode sweep directed chain)
	add_test(NAME mldr_m68k_jit_diff_${mode} COMMAND mldr_m68k_jit_diff_test ${mode})
	set_tests_properties(mldr_m68k_jit_diff_${mode} PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>"
		SKIP_RETURN_CODE 77 TIMEOUT 300)
endforeach()
# the random programs, 100000 in all: one entry per seed, so that no entry is close to its time limit on a slow machine
foreach(seed 1 2 3 4)
	add_test(NAME mldr_m68k_jit_diff_blocks_${seed} COMMAND mldr_m68k_jit_diff_test -n 25000 blocks ${seed})
	set_tests_properties(mldr_m68k_jit_diff_blocks_${seed} PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>"
		SKIP_RETURN_CODE 77 TIMEOUT 300)
endforeach()

# The same tests with guest memory in a window at another host address (tests/mldr/m68k_test_window.h). macOS has no addresses
# below 4 GiB to give, so there they are always built so.
foreach(check engine sane sane_pack)
	set_tests_properties(mldr_m68k_${check} PROPERTIES TIMEOUT 120)
	if (APPLE)
		target_compile_definitions(mldr_m68k_${check}_test PRIVATE M68K_TEST_WINDOW)
	elseif (NOT TARGET mldr_m68k_${check}_window_test)   # the engine test's window program is made above, with its JIT switch and variants
		add_executable(mldr_m68k_${check}_window_test ${M68K_ROOT}/tests/mldr/m68k_${check}.c)
		target_include_directories(mldr_m68k_${check}_window_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
		target_compile_definitions(mldr_m68k_${check}_window_test PRIVATE M68K_TEST_WINDOW)
		target_compile_options(mldr_m68k_${check}_window_test PRIVATE -pthread)
		target_link_options(mldr_m68k_${check}_window_test PRIVATE -pthread)
		target_link_libraries(mldr_m68k_${check}_window_test PRIVATE darling-m68k-elf)
		add_test(NAME mldr_m68k_${check}_window COMMAND mldr_m68k_${check}_window_test)
		set_tests_properties(mldr_m68k_${check}_window PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>"
			SKIP_RETURN_CODE 77 TIMEOUT 120)
	endif()
endforeach()

# A bus error of the MMU in a run ends with POLL and HALTED, not the process (tests/mldr/m68k_engine_busfault.c): in a window on
# macOS, at the guest's own addresses on Linux, where the same catch in m68k_run applies
add_executable(mldr_m68k_engine_busfault_test ${M68K_ROOT}/tests/mldr/m68k_engine_busfault.c)
target_include_directories(mldr_m68k_engine_busfault_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${M68K_ROOT}/tests/mldr)
if (APPLE)
	target_compile_definitions(mldr_m68k_engine_busfault_test PRIVATE M68K_TEST_WINDOW)
endif()
target_link_libraries(mldr_m68k_engine_busfault_test PRIVATE darling-m68k-elf)
add_test(NAME mldr_m68k_engine_busfault COMMAND mldr_m68k_engine_busfault_test)
set_tests_properties(mldr_m68k_engine_busfault PROPERTIES TIMEOUT 180 ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>")

# The engine in a window, on macOS: the time zone comes from the caller (tests/mldr/m68k_engine_zone.c), and its stores outside a
# run are under the fault guard (tests/mldr/m68k_engine_guard.c)
if (APPLE)
	add_executable(mldr_m68k_engine_guard_test ${M68K_ROOT}/tests/mldr/m68k_engine_guard.c)
	target_include_directories(mldr_m68k_engine_guard_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${M68K_ROOT}/tests/mldr)
	target_compile_definitions(mldr_m68k_engine_guard_test PRIVATE M68K_TEST_WINDOW)
	target_compile_options(mldr_m68k_engine_guard_test PRIVATE -pthread)
	target_link_options(mldr_m68k_engine_guard_test PRIVATE -pthread)
	target_link_libraries(mldr_m68k_engine_guard_test PRIVATE darling-m68k-elf)
	add_test(NAME mldr_m68k_engine_guard COMMAND mldr_m68k_engine_guard_test)
	set_tests_properties(mldr_m68k_engine_guard PROPERTIES TIMEOUT 180)
	add_executable(mldr_m68k_engine_zone_test ${M68K_ROOT}/tests/mldr/m68k_engine_zone.c)
	target_include_directories(mldr_m68k_engine_zone_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${M68K_ROOT}/tests/mldr)
	target_compile_definitions(mldr_m68k_engine_zone_test PRIVATE M68K_TEST_WINDOW)
	target_link_libraries(mldr_m68k_engine_zone_test PRIVATE darling-m68k-elf)
	add_test(NAME mldr_m68k_engine_zone COMMAND mldr_m68k_engine_zone_test)
	set_tests_properties(mldr_m68k_engine_zone PROPERTIES TIMEOUT 180)
endif()

# The provider shim of the host-library bridge (macos/m68k_bridge.h) and its host-side tests. The shim is a plain C object that
# the macOS host executables link; without the bridge it is called directly.
if (APPLE)
	# The engine for a host executable is ONE prelinked object that exports m68k_* only (emu_m68k.exports, written above): as an
	# archive it would replace the host's operator new (emu_m68k_alloc.cpp defines them all), and a dylib needs a load path that
	# the host's one signed executable has no story for. tests/mldr/m68kb_link.cpp and the nm test below prove that nothing leaks.
	# What the bridged build is, in one place: no fallback that asks the C library for the time zone (the macros of emu_m68k.cpp). The
	# JIT of the 68k engine, when it comes, is left out here too: a definition of this list, never a default or a switch at run time.
	set(M68K_BRIDGED_DEFS M68K_BRIDGED_BUILD)
	add_library(m68k_engine_objs OBJECT emu_m68k.cpp emu_m68k_alloc.cpp emu_m68k_trace.cpp emu_m68k_sane.cpp emu_m68k_sane_dec.cpp
		emu_m68k_sane_elems.cpp)
	set_target_properties(m68k_engine_objs PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON POSITION_INDEPENDENT_CODE ON
		CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
	target_include_directories(m68k_engine_objs PRIVATE ${M68K_ROOT}/src/frameworks/CoreServices/src/CarbonCore)
	target_compile_definitions(m68k_engine_objs PRIVATE ${M68K_BRIDGED_DEFS})
	target_link_libraries(m68k_engine_objs PRIVATE moira)
	if (CMAKE_OSX_ARCHITECTURES)
		set(M68K_LD_ARCH ${CMAKE_OSX_ARCHITECTURES})
		list(LENGTH CMAKE_OSX_ARCHITECTURES M68K_NARCH)
		if (M68K_NARCH GREATER 1)
			message(FATAL_ERROR "the provider shim's prelinked engine object is made by one ld -r per architecture: CMAKE_OSX_ARCHITECTURES has ${M68K_NARCH} (${CMAKE_OSX_ARCHITECTURES}); configure one build directory per architecture")
		endif()
	else()
		set(M68K_LD_ARCH ${CMAKE_HOST_SYSTEM_PROCESSOR})
	endif()
	set(M68K_PRELINKED ${CMAKE_CURRENT_BINARY_DIR}/m68k_engine_prelinked.o)
	add_custom_command(OUTPUT ${M68K_PRELINKED}
		COMMAND ld -r -arch ${M68K_LD_ARCH} -exported_symbols_list ${CMAKE_CURRENT_BINARY_DIR}/emu_m68k.exports
			$<TARGET_OBJECTS:m68k_engine_objs> -force_load $<TARGET_FILE:moira> -o ${M68K_PRELINKED}
		# the object files themselves: a target name alone does not make the command run again when a source of the engine changed
		DEPENDS m68k_engine_objs $<TARGET_OBJECTS:m68k_engine_objs> moira $<TARGET_FILE:moira> ${CMAKE_CURRENT_BINARY_DIR}/emu_m68k.exports VERBATIM COMMAND_EXPAND_LISTS)
	add_custom_target(m68k_engine_prelinked_object DEPENDS ${M68K_PRELINKED})
	add_library(m68k_engine_prelinked INTERFACE)
	add_dependencies(m68k_engine_prelinked m68k_engine_prelinked_object)
	target_link_libraries(m68k_engine_prelinked INTERFACE ${M68K_PRELINKED} c++)
	# only m68k_* are defined and visible in it, and of the JIT's names only the two that emu_m68k.map exports (listed by name, never by prefix); the script says more
	add_test(NAME mldr_m68k_prelinked_exports COMMAND sh ${M68K_ROOT}/tests/mldr/m68k_prelinked_exports.sh ${M68K_PRELINKED})

	add_library(m68k_bridge_shim STATIC macos/m68k_bridge.c)
	target_include_directories(m68k_bridge_shim PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/macos)
	target_compile_options(m68k_bridge_shim PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(m68k_bridge_shim PUBLIC m68k_engine_prelinked)
	# what links the shim must see a new prelinked object: the interface library alone is not a build dependency of the tests
	add_dependencies(m68k_bridge_shim m68k_engine_prelinked_object)
	add_executable(mldr_m68kb_link_test ${M68K_ROOT}/tests/mldr/m68kb_link.c ${M68K_ROOT}/tests/mldr/m68kb_link_new.cpp)
	target_include_directories(mldr_m68kb_link_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${M68K_ROOT}/tests/mldr)
	target_compile_options(mldr_m68kb_link_test PRIVATE $<$<COMPILE_LANGUAGE:C>:-std=gnu11> -pthread)
	target_link_options(mldr_m68kb_link_test PRIVATE -pthread)
	target_link_libraries(mldr_m68kb_link_test PRIVATE m68k_bridge_shim)
	add_test(NAME mldr_m68kb_link COMMAND mldr_m68kb_link_test)
	foreach(check flat handles safety run signals)
		add_executable(mldr_m68kb_${check}_test ${M68K_ROOT}/tests/mldr/m68kb_${check}.c)
		target_include_directories(mldr_m68kb_${check}_test PRIVATE ${M68K_ROOT}/tests/mldr)
		target_compile_options(mldr_m68kb_${check}_test PRIVATE -std=gnu11 -Wall -Wextra -pthread)
		target_link_options(mldr_m68kb_${check}_test PRIVATE -pthread)
		target_link_libraries(mldr_m68kb_${check}_test PRIVATE m68k_bridge_shim)
		add_test(NAME mldr_m68kb_${check} COMMAND mldr_m68kb_${check}_test)
		set_tests_properties(mldr_m68kb_${check} PROPERTIES TIMEOUT 180)
	endforeach()
	# What cfm_m68k.c's region must be aligned to where cfm_m68k_stub.c is built: the host's largest page (cfm_m68k_internal.h). The
	# one place that says so: every target that builds either file takes it from here, and the stub refuses a smaller one.
	set(CFM_HOST_ALIGN 0x4000u)
	# The guest side of the bridge (LaunchCFMApp/cfm_m68k_stub.c) over the shim in one process: its functions under other names
	# (tests/mldr/m68kb_guest_hooks.h), as the process has the engine's own m68k_create and the rest.
	set(CFM_LAUNCHER_STUB_DIR ${M68K_ROOT}/src/frameworks/Carbon/LaunchCFMApp)
	add_executable(mldr_m68kb_guest_test ${M68K_ROOT}/tests/mldr/m68kb_guest.c ${CFM_LAUNCHER_STUB_DIR}/cfm_m68k_stub.c)
	target_include_directories(mldr_m68kb_guest_test PRIVATE ${M68K_ROOT}/tests/mldr ${CFM_LAUNCHER_STUB_DIR})
	target_compile_options(mldr_m68kb_guest_test PRIVATE -std=gnu11 -Wall -Wextra -pthread
		-include ${M68K_ROOT}/tests/mldr/m68kb_guest_hooks.h)
	target_compile_definitions(mldr_m68kb_guest_test PRIVATE CFM_M68K_REGION_ALIGN=${CFM_HOST_ALIGN})
	target_link_options(mldr_m68kb_guest_test PRIVATE -pthread)
	target_link_libraries(mldr_m68kb_guest_test PRIVATE m68k_bridge_shim)
	add_test(NAME mldr_m68kb_guest COMMAND ${M68K_ROOT}/tests/mldr/with_limit.sh 170 $<TARGET_FILE:mldr_m68kb_guest_test>)
	set_tests_properties(mldr_m68kb_guest PROPERTIES TIMEOUT 180)
	# the time limit comes from a parent that kills (tests/mldr/with_limit.sh), not from the test; one probe loops on purpose and must be
	# ended by it (exit 124)
	add_test(NAME mldr_with_limit COMMAND ${M68K_ROOT}/tests/mldr/with_limit_test.sh ${M68K_ROOT}/tests/mldr/with_limit.sh)
	set_tests_properties(mldr_with_limit PROPERTIES TIMEOUT 30)
	# the wrapper's own time zone (no seam), against the host libc's
	add_executable(mldr_m68kb_zone_real_test ${M68K_ROOT}/tests/mldr/m68kb_zone_real.c)
	target_include_directories(mldr_m68kb_zone_real_test PRIVATE ${CFM_LAUNCHER_STUB_DIR})
	target_compile_options(mldr_m68kb_zone_real_test PRIVATE -std=gnu11 -Wall -Wextra)
	target_compile_definitions(mldr_m68kb_zone_real_test PRIVATE CFM_M68K_REGION_ALIGN=${CFM_HOST_ALIGN})
	target_include_directories(mldr_m68kb_zone_real_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${M68K_ROOT}/src/frameworks/Carbon/Classic)
	target_link_libraries(mldr_m68kb_zone_real_test PRIVATE m68k_bridge_shim)
	add_test(NAME mldr_m68kb_zone_real COMMAND mldr_m68kb_zone_real_test)
	set_tests_properties(mldr_m68kb_zone_real PROPERTIES TIMEOUT 60)
	# the out parameters of the flat calls: the header's prototypes, its annotations and the wrapper's calls must agree
	find_package(Python3 COMPONENTS Interpreter)
	if (Python3_FOUND)
		add_test(NAME mldr_m68kb_outs_check COMMAND ${Python3_EXECUTABLE} -I ${M68K_ROOT}/tests/mldr/m68kb_outs_check.py)
	else()
		# not silent: a warning now, and a test that ctest lists as skipped by name
		message(WARNING "no Python 3: mldr_m68kb_outs_check will be skipped")
		add_test(NAME mldr_m68kb_outs_check COMMAND sh -c "echo 'SKIPPED: mldr_m68kb_outs_check needs Python 3, which was not found'; exit 77")
	endif()
	set_tests_properties(mldr_m68kb_outs_check PROPERTIES TIMEOUT 30 SKIP_RETURN_CODE 77)
	# the wrapper as a PowerPC object, with the list of what it leaves undefined; skipped (77) where PPC_PREFIX has no compiler
	add_test(NAME mldr_m68kb_ppc_check COMMAND ${M68K_ROOT}/tests/mldr/m68kb_ppc_check.sh)
	set_tests_properties(mldr_m68kb_ppc_check PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
	# LaunchCFMApp's 68k host over that wrapper: cfm_m68k.c's calls on the engine are renamed to the wrapper's (m68kb_guest_rename.h)
	if (NOT TARGET cfm_core)
		message(FATAL_ERROR "the bridged cfm test (mldr_m68kb_cfm) needs the cfm_core target of src/libpef/tests")
	else()
		add_library(m68kb_cfm_host OBJECT ${CFM_LAUNCHER_STUB_DIR}/cfm_m68k.c ${CFM_LAUNCHER_STUB_DIR}/cfm_m68k_marshal.c)
		target_compile_options(m68kb_cfm_host PRIVATE -std=c11 -Wall -Wextra -Wpedantic -include
			${M68K_ROOT}/tests/mldr/m68kb_guest_rename.h)
		target_compile_definitions(m68kb_cfm_host PRIVATE CFM_M68K_REGION_ALIGN=${CFM_HOST_ALIGN})
		target_include_directories(m68kb_cfm_host PUBLIC ${CFM_LAUNCHER_STUB_DIR} ${CMAKE_CURRENT_SOURCE_DIR}
			${M68K_ROOT}/src/frameworks/Carbon/Classic)
		target_link_libraries(m68kb_cfm_host PUBLIC cfm_core)
		add_executable(mldr_m68kb_cfm_test ${M68K_ROOT}/tests/mldr/m68kb_cfm.c ${CFM_LAUNCHER_STUB_DIR}/cfm_m68k_stub.c)
		target_include_directories(mldr_m68kb_cfm_test PRIVATE ${M68K_ROOT}/tests/mldr ${CFM_LAUNCHER_STUB_DIR})
		target_compile_options(mldr_m68kb_cfm_test PRIVATE -std=gnu11 -Wall -Wextra -pthread
			-include ${M68K_ROOT}/tests/mldr/m68kb_guest_hooks.h)
		target_compile_definitions(mldr_m68kb_cfm_test PRIVATE CFM_M68K_REGION_ALIGN=${CFM_HOST_ALIGN})
		target_link_options(mldr_m68kb_cfm_test PRIVATE -pthread)
		target_link_libraries(mldr_m68kb_cfm_test PRIVATE m68k_bridge_shim m68kb_cfm_host)
		add_test(NAME mldr_m68kb_cfm COMMAND ${M68K_ROOT}/tests/mldr/with_limit.sh 170 $<TARGET_FILE:mldr_m68kb_cfm_test>)
		set_tests_properties(mldr_m68kb_cfm PROPERTIES TIMEOUT 180)
		# The program of the PowerPC guest proof (tests/mldr/macos/ppcguest_m68k) on the host, against the shim, through the wrapper and the
		# model of the bridge: the same proof.c that the guest runs. Its own object libraries, as the wrapper and the program are built with
		# other names and macros than the tests above.
		set(PROOF_DIR ${M68K_ROOT}/tests/mldr/macos/ppcguest_m68k)
		add_library(m68kb_proof_wrapper OBJECT ${CFM_LAUNCHER_STUB_DIR}/cfm_m68k_stub.c)
		target_include_directories(m68kb_proof_wrapper PRIVATE ${CFM_LAUNCHER_STUB_DIR} ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/macos)
		target_compile_options(m68kb_proof_wrapper PRIVATE -std=gnu11 -Wall -Wextra "SHELL:-include ${M68K_ROOT}/tests/mldr/m68kb_guest_hooks.h"
			"SHELL:-include ${PROOF_DIR}/proof_bridge_rename.h")
		target_compile_definitions(m68kb_proof_wrapper PRIVATE CFM_M68K_REGION_ALIGN=${CFM_HOST_ALIGN})
		add_library(m68kb_proof_program OBJECT ${PROOF_DIR}/proof.c)
		target_include_directories(m68kb_proof_program PRIVATE ${PROOF_DIR} ${CFM_LAUNCHER_STUB_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
		target_compile_options(m68kb_proof_program PRIVATE -std=gnu11 -Wall -Wextra "SHELL:-include ${M68K_ROOT}/tests/mldr/m68kb_guest_rename.h")
		add_executable(mldr_proof_native ${PROOF_DIR}/proof_native.c ${PROOF_DIR}/proof_bridge.c
			$<TARGET_OBJECTS:m68kb_proof_wrapper> $<TARGET_OBJECTS:m68kb_proof_program>)
		target_include_directories(mldr_proof_native PRIVATE ${PROOF_DIR} ${M68K_ROOT}/tests/mldr ${CFM_LAUNCHER_STUB_DIR})
		target_compile_options(mldr_proof_native PRIVATE -std=gnu11 -Wall -Wextra -pthread)
		target_compile_definitions(mldr_proof_native PRIVATE CFM_M68K_REGION_ALIGN=${CFM_HOST_ALIGN})
		target_link_options(mldr_proof_native PRIVATE -pthread)
		target_link_libraries(mldr_proof_native PRIVATE m68k_bridge_shim m68kb_cfm_host)
		add_test(NAME mldr_proof_native COMMAND ${M68K_ROOT}/tests/mldr/with_limit.sh 120 $<TARGET_FILE:mldr_proof_native>)
		set_tests_properties(mldr_proof_native PROPERTIES TIMEOUT 150)
		# the proof as PowerPC objects, and the libSystem names it needs (skipped, 77, without the compiler)
		add_test(NAME mldr_proof_ppc_objects COMMAND ${PROOF_DIR}/ppc_objects.sh)
		set_tests_properties(mldr_proof_ppc_objects PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
	endif()
	# the speed of the engine through the shim: run by hand, it prints (tests/mldr/m68kb_bench.c)
	add_executable(mldr_m68kb_bench ${M68K_ROOT}/tests/mldr/m68kb_bench.c)
	target_include_directories(mldr_m68kb_bench PRIVATE ${M68K_ROOT}/tests/mldr)
	target_compile_options(mldr_m68kb_bench PRIVATE -std=gnu11 -Wall -Wextra)
	target_link_libraries(mldr_m68kb_bench PRIVATE m68k_bridge_shim)
endif()

# The 68000 instruction tests of SingleStepTests, whose files tests/mldr/m68k_conform.sh fetches: ctest runs only the
# runner's check of itself, as they are not in this repository
add_executable(mldr_m68k_conform ${M68K_ROOT}/tests/mldr/m68k_conform.c)
target_include_directories(mldr_m68k_conform PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(mldr_m68k_conform PRIVATE M68K_TEST_WINDOW)
target_link_libraries(mldr_m68k_conform PRIVATE darling-m68k-elf)
add_test(NAME mldr_m68k_conform_self_check COMMAND mldr_m68k_conform --self-check)
set_tests_properties(mldr_m68k_conform_self_check PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>"
	TIMEOUT 120)

# The trap dispatcher in the stub page (src/frameworks/Carbon/Classic/classic_dispatch.s), run on this engine over an image
# from the classic image builder.
if (TARGET classic_image)
	add_executable(classic_dispatch_test ${M68K_ROOT}/tests/m68k-classic/check_dispatch.c)
	target_include_directories(classic_dispatch_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${M68K_ROOT}/tests/m68k-classic)
	target_compile_options(classic_dispatch_test PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(classic_dispatch_test PRIVATE darling-m68k-elf classic_image cfm_front)
	add_test(NAME classic_dispatch COMMAND classic_dispatch_test)
	set_tests_properties(classic_dispatch PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>")
	m68k_add_jit_variants(classic_dispatch classic_dispatch_test)

	# The Segment Loader's routines (classic_segload.c) on this engine, through that dispatcher.
	add_executable(classic_segload_test ${M68K_ROOT}/tests/m68k-classic/check_segload.c)
	target_include_directories(classic_segload_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${M68K_ROOT}/tests/m68k-classic)
	target_compile_options(classic_segload_test PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(classic_segload_test PRIVATE darling-m68k-elf classic_image cfm_front)
	add_test(NAME classic_segload COMMAND classic_segload_test)
	set_tests_properties(classic_segload PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>")
	m68k_add_jit_variants(classic_segload classic_segload_test)

	# The host adapter and the loader of a CFM-68K application on a classic image (classic_cfm68k_load.c). The application fixture of
	# tests/m68k-classic/cfm68k: the resources gen_container.py writes from the committed prebuilt bytes (rseg1_noimports.bin is the
	# container the loader tests prepare).
	find_package(Python3 COMPONENTS Interpreter REQUIRED)
	set(CFM68K_FIXTURE ${M68K_ROOT}/tests/m68k-classic/cfm68k)
	set(CFM68K_GEN_DIR ${CMAKE_CURRENT_BINARY_DIR}/cfm68k-fixture)
	add_custom_command(OUTPUT ${CFM68K_GEN_DIR}/rseg1_noimports.bin
		COMMAND ${CMAKE_COMMAND} -E make_directory ${CFM68K_GEN_DIR}
		COMMAND ${CMAKE_COMMAND} -E copy ${CFM68K_FIXTURE}/prebuilt/segloader.bin ${CFM68K_GEN_DIR}/segloader.bin
		COMMAND ${Python3_EXECUTABLE} -B -I ${CFM68K_FIXTURE}/gen_container.py ${CFM68K_GEN_DIR}
		DEPENDS ${CFM68K_FIXTURE}/gen_container.py ${CFM68K_FIXTURE}/cfm68k.inc ${CFM68K_FIXTURE}/prebuilt/segloader.bin
			${M68K_ROOT}/tests/m68k-classic/common/incparse.py
		VERBATIM)
	add_custom_target(cfm68k_fixture DEPENDS ${CFM68K_GEN_DIR}/rseg1_noimports.bin)
	# The launcher's test (check_launch.c) also launches the fixture as a file, when both are part of the build.
	if(TARGET test_classic_launch)
		add_dependencies(test_classic_launch cfm68k_fixture)
		target_compile_definitions(test_classic_launch PRIVATE CFM68K_GEN_DIR="${CFM68K_GEN_DIR}" CFM68K_PREBUILT_DIR="${CFM68K_FIXTURE}/prebuilt")
	endif()
	add_executable(classic_cfm68k_load_test ${M68K_ROOT}/tests/m68k-classic/check_cfm68k_load.c ${M68K_ROOT}/tests/m68k-classic/glue_import_data.c)
	add_dependencies(classic_cfm68k_load_test cfm68k_fixture)
	target_include_directories(classic_cfm68k_load_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${M68K_ROOT}/tests/m68k-classic
		${M68K_ROOT}/tests/ppc-cfm)
	target_compile_options(classic_cfm68k_load_test PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(classic_cfm68k_load_test PRIVATE darling-m68k-elf classic_cfm68k_load classic_image)
	add_test(NAME classic_cfm68k_load COMMAND classic_cfm68k_load_test ${CFM68K_GEN_DIR} ${CFM68K_FIXTURE}/prebuilt)
	set_tests_properties(classic_cfm68k_load PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>")

	# The prepared application on the engine: init patches the traps, calls through the jump table and a vector (MODEL %_segLoader).
	add_executable(classic_cfm68k_run_test ${M68K_ROOT}/tests/m68k-classic/check_cfm68k_run.c ${M68K_ROOT}/tests/m68k-classic/glue_import_data.c)
	add_dependencies(classic_cfm68k_run_test cfm68k_fixture)
	target_include_directories(classic_cfm68k_run_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${M68K_ROOT}/tests/m68k-classic
		${M68K_ROOT}/tests/ppc-cfm)
	target_compile_options(classic_cfm68k_run_test PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(classic_cfm68k_run_test PRIVATE darling-m68k-elf classic_cfm68k_load classic_image)
	add_test(NAME classic_cfm68k_run COMMAND classic_cfm68k_run_test ${CFM68K_GEN_DIR} ${CFM68K_FIXTURE}/prebuilt)
	set_tests_properties(classic_cfm68k_run PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>")
	m68k_add_jit_variants(classic_cfm68k_run classic_cfm68k_run_test ${CFM68K_GEN_DIR} ${CFM68K_FIXTURE}/prebuilt)

	# R1 runtime trap and unlisted low-memory trace tests on this engine with Classic metadata.
	add_executable(classic_trace_test ${M68K_ROOT}/tests/m68k-classic/check_trace.c)
	target_include_directories(classic_trace_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${M68K_ROOT}/tests/m68k-classic)
	target_compile_options(classic_trace_test PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(classic_trace_test PRIVATE darling-m68k-elf classic_image cfm_front)
	add_test(NAME classic_trace COMMAND classic_trace_test)
	set_tests_properties(classic_trace PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>")

	# The generated trap glue on 68k programs: hand-encoded routines call the traps trap-status.tsv serves with Darling functions,
	# through the dispatcher and classic_glue_find, over the weak stand-ins of those functions (classic_glue_mocks.c).
	add_executable(classic_glue_68k_test ${M68K_ROOT}/tests/m68k-classic/check_glue_68k.c)
	target_include_directories(classic_glue_68k_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${M68K_ROOT}/tests/m68k-classic)
	target_compile_options(classic_glue_68k_test PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(classic_glue_68k_test PRIVATE darling-m68k-elf classic_glue classic_image cfm_front)
	add_test(NAME classic_glue_68k COMMAND classic_glue_68k_test)
	set_tests_properties(classic_glue_68k PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>")
	m68k_add_jit_variants(classic_glue_68k classic_glue_68k_test)

	add_executable(classic_sane_test ${M68K_ROOT}/tests/m68k-classic/check_sane.c)
	target_include_directories(classic_sane_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${M68K_ROOT}/tests/m68k-classic)
	target_compile_options(classic_sane_test PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(classic_sane_test PRIVATE darling-m68k-elf classic_image cfm_front)
	add_test(NAME classic_sane COMMAND classic_sane_test)
	set_tests_properties(classic_sane PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>")
	m68k_add_jit_variants(classic_sane classic_sane_test)

	# The 68k run loop (classic_run.c, which LaunchCFMApp links) on this engine: how a run ends and what it reports, over the mock Carbon
	# of the test and the generated glue's stand-ins.
	add_library(classic_run_host STATIC ${M68K_ROOT}/src/frameworks/Carbon/Classic/classic_run.c ${M68K_ROOT}/src/frameworks/Carbon/Classic/classic_mm.c ${M68K_ROOT}/src/frameworks/Carbon/Classic/classic_dcmp.c
		${M68K_ROOT}/src/frameworks/Carbon/Classic/classic_vbl.c ${M68K_ROOT}/src/frameworks/Carbon/Classic/classic_toolbox.c
		${M68K_ROOT}/src/frameworks/Carbon/Classic/classic_tmgr.c ${M68K_ROOT}/src/frameworks/Carbon/Classic/classic_notify.c ${M68K_ROOT}/src/frameworks/Carbon/Classic/classic_lists.c
		${M68K_ROOT}/src/frameworks/Carbon/Classic/classic_controls.c
		${M68K_ROOT}/src/frameworks/Carbon/Classic/classic_procs.c ${M68K_ROOT}/src/frameworks/Carbon/Classic/classic_idle_trace.c
		${M68K_ROOT}/src/frameworks/Carbon/LaunchCFMApp/cfm_mixedmode.c ${M68K_ROOT}/src/frameworks/Carbon/LaunchCFMApp/cfm_run.c
		${M68K_ROOT}/src/frameworks/Carbon/LaunchCFMApp/cfm_upp.c ${M68K_ROOT}/src/frameworks/Carbon/LaunchCFMApp/cfm_codepool.c
		${M68K_ROOT}/src/frameworks/Carbon/LaunchCFMApp/cfm_resfork.c ${M68K_ROOT}/tests/m68k-classic/desk_stubs.c)
	target_include_directories(classic_run_host PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${M68K_ROOT}/src/frameworks/Carbon/Classic)
	target_compile_options(classic_run_host PRIVATE -std=c11 -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion)
	target_compile_definitions(classic_run_host PRIVATE _GNU_SOURCE)
	target_compile_options(classic_run_host PUBLIC -pthread)
	target_link_options(classic_run_host PUBLIC -pthread)
	target_link_libraries(classic_run_host PUBLIC darling-m68k-elf classic_mem classic_glue classic_image classic_cfm)
	add_executable(classic_run_test ${M68K_ROOT}/tests/m68k-classic/check_run.c ${M68K_ROOT}/tests/m68k-classic/glue_import_data.c)
	target_include_directories(classic_run_test PRIVATE ${M68K_ROOT}/tests/m68k-classic)
	target_compile_options(classic_run_test PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(classic_run_test PRIVATE classic_run_host)
	add_test(NAME classic_run COMMAND classic_run_test)
	set_tests_properties(classic_run PROPERTIES TIMEOUT 60 PASS_REGULAR_EXPRESSION "PASS: [0-9]+ checks" ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>")
	m68k_add_jit_variants(classic_run classic_run_test)

	# The Code Fragment Manager's API for 68k code on the engine (plan task C7-4b): a fragment loaded, found, called and closed by hand-encoded
	# code, its init and term routines, and a callback thread that enters the API during an init routine (it must end, not wait: the timeout)
	add_executable(classic_cfm_run_test ${M68K_ROOT}/tests/m68k-classic/check_cfm_run.c ${M68K_ROOT}/tests/m68k-classic/glue_import_data.c)
	target_include_directories(classic_cfm_run_test PRIVATE ${M68K_ROOT}/tests/m68k-classic ${M68K_ROOT}/tests/ppc-cfm)
	target_compile_options(classic_cfm_run_test PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(classic_cfm_run_test PRIVATE classic_run_host)
	add_test(NAME classic_cfm_run COMMAND classic_cfm_run_test)
	set_tests_properties(classic_cfm_run PROPERTIES TIMEOUT 60 PASS_REGULAR_EXPRESSION "PASS: [0-9]+ checks" ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>")
	m68k_add_jit_variants(classic_cfm_run classic_cfm_run_test)

	# The start of a CFM-68K application by classic_run (plan task C5-3b1a): init with the init block, then main, through cfm_run
	add_executable(classic_cfm68k_start_test ${M68K_ROOT}/tests/m68k-classic/check_cfm68k_start.c ${M68K_ROOT}/tests/m68k-classic/glue_import_data.c)
	add_dependencies(classic_cfm68k_start_test cfm68k_fixture)
	target_include_directories(classic_cfm68k_start_test PRIVATE ${M68K_ROOT}/tests/m68k-classic ${M68K_ROOT}/tests/ppc-cfm)
	target_compile_options(classic_cfm68k_start_test PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(classic_cfm68k_start_test PRIVATE classic_run_host classic_cfm68k_load)
	add_test(NAME classic_cfm68k_start COMMAND classic_cfm68k_start_test ${CFM68K_GEN_DIR} ${CFM68K_FIXTURE}/prebuilt)
	set_tests_properties(classic_cfm68k_start PROPERTIES TIMEOUT 60 PASS_REGULAR_EXPRESSION "PASS: [0-9]+ checks" ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>")
	m68k_add_jit_variants(classic_cfm68k_start classic_cfm68k_start_test ${CFM68K_GEN_DIR} ${CFM68K_FIXTURE}/prebuilt)

	# The same tests with guest memory in a window at another host address, as on a host that has no addresses below 4 GiB to give
	# (macOS, where they always run so: tests/m68k-classic/classic_engine_test.h)
	if (NOT APPLE)
		foreach(check dispatch segload trace glue_68k sane run cfm_run cfm68k_run cfm68k_start)
			set(CHECK_ARGS)
			if (check MATCHES "^cfm68k_")
				set(CHECK_ARGS ${CFM68K_GEN_DIR} ${CFM68K_FIXTURE}/prebuilt)
			endif()
			add_test(NAME classic_${check}_window COMMAND classic_${check}_test ${CHECK_ARGS})
			set_tests_properties(classic_${check}_window PROPERTIES TIMEOUT 60
				ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>;CLASSIC_TEST_WINDOW=1")
			# the tests that say so when they are done: a program that ends its run early may exit with 0
			if (check MATCHES "run$|start$")
				set_tests_properties(classic_${check}_window PROPERTIES PASS_REGULAR_EXPRESSION "PASS: [0-9]+ checks, 0 failures")
			endif()
		endforeach()
	endif()
endif()

# LaunchCFMApp's CFM-68K call (task C2): cfm_m68k.c runs a CFM-68K routine on this engine. Its host test prepares a byte-built
# fragment through cfm_core (src/libpef/tests, which src/CMakeLists.txt configures before this directory) and calls its routines;
# the launcher itself does not link it yet (the engine reaches it through the hostlib bridge, task L5). A configure without
# cfm_core is an error, so that the test cannot go missing from a job that asks for it.
if (NOT TARGET cfm_core)
	message(FATAL_ERROR "the cfm_m68k_call test needs the cfm_core target of src/libpef/tests, which is not configured")
endif()
set(CFM_LAUNCHER_DIR ${M68K_ROOT}/src/frameworks/Carbon/LaunchCFMApp)
add_library(cfm_m68k STATIC ${CFM_LAUNCHER_DIR}/cfm_m68k.c ${CFM_LAUNCHER_DIR}/cfm_mm68k.c ${CFM_LAUNCHER_DIR}/cfm_m68k_marshal.c)
target_compile_options(cfm_m68k PRIVATE -std=c11 -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion)
target_include_directories(cfm_m68k PUBLIC ${CFM_LAUNCHER_DIR} ${CMAKE_CURRENT_SOURCE_DIR} ${M68K_ROOT}/src/frameworks/Carbon/Classic)
target_link_libraries(cfm_m68k PUBLIC cfm_core darling-m68k-elf)
if (TARGET classic_cfm68k_marshal)
	target_link_libraries(cfm_m68k PRIVATE classic_cfm68k_marshal)
endif()

add_executable(test_cfm_m68k_call ${M68K_ROOT}/tests/ppc-cfm/check_m68k_call.c)
target_compile_options(test_cfm_m68k_call PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_m68k_call PRIVATE ${M68K_ROOT}/tests/ppc-cfm)
target_link_libraries(test_cfm_m68k_call PRIVATE cfm_m68k)
add_test(NAME cfm_m68k_call COMMAND test_cfm_m68k_call)
set_tests_properties(cfm_m68k_call PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>"
	SKIP_RETURN_CODE 77 TIMEOUT 60)
m68k_add_jit_variants(cfm_m68k_call test_cfm_m68k_call)

if (TARGET classic_cfm68k_marshal)
	add_executable(test_cfm_m68k_imports ${M68K_ROOT}/tests/ppc-cfm/check_m68k_imports.c)
	target_compile_options(test_cfm_m68k_imports PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
	target_include_directories(test_cfm_m68k_imports PRIVATE ${M68K_ROOT}/tests/ppc-cfm)
	target_link_libraries(test_cfm_m68k_imports PRIVATE cfm_m68k)
	add_test(NAME cfm_m68k_imports COMMAND test_cfm_m68k_imports)
	set_tests_properties(cfm_m68k_imports PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>"
		SKIP_RETURN_CODE 77 TIMEOUT 60)
	m68k_add_jit_variants(cfm_m68k_imports test_cfm_m68k_imports)
endif()

# The same tests with guest memory in a window at another host address, as macOS always runs them (tests/ppc-cfm/cfm_low_probe.h)
if (NOT APPLE)
	foreach(check call imports)
		if (TARGET test_cfm_m68k_${check})
			add_test(NAME cfm_m68k_${check}_window COMMAND test_cfm_m68k_${check})
			set_tests_properties(cfm_m68k_${check}_window PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60
				ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>;CLASSIC_TEST_WINDOW=1")
		endif()
	endforeach()
endif()

# The proof of task C2: PowerPC code (the main of tests/ppc-cfm/call68k_main.s, assembled by the ppc toolchain's as) calls an
# exported routine of a CFM-68K library through one bridge routine, on the PowerPC interpreter of the harness
# tests/ppc-cfm/pefrun.c and this engine. It exits 77 without the assembler, so it is registered where the toolchain is
# (DARLING_PPC_TOOLCHAIN, as the ppc-build job passes it); other jobs do not run it.
if (TARGET darling-ppc)
	add_library(cfm_pefrun STATIC ${M68K_ROOT}/tests/ppc-cfm/pefrun.c)
	target_compile_options(cfm_pefrun PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_include_directories(cfm_pefrun PUBLIC ${M68K_ROOT}/tests/ppc-cfm ${M68K_ROOT}/src/startup/mldr)
	target_link_libraries(cfm_pefrun PUBLIC cfm_core darling-ppc)

	add_executable(test_cfm_ppc_to_m68k ${M68K_ROOT}/tests/ppc-cfm/run_m68k_call.c)
	target_compile_options(test_cfm_ppc_to_m68k PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(test_cfm_ppc_to_m68k PRIVATE cfm_pefrun cfm_m68k)
	add_test(NAME cfm_ppc_to_m68k COMMAND test_cfm_ppc_to_m68k ${M68K_ROOT}/tests/ppc-cfm/call68k_main.s)
	set(CFM_PPC_TO_M68K_ENV "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>:$<TARGET_FILE_DIR:darling-ppc>")
	if (DARLING_PPC_TOOLCHAIN)
		list(APPEND CFM_PPC_TO_M68K_ENV "DARLING_PPC_TOOLCHAIN=${DARLING_PPC_TOOLCHAIN}")
	endif()
	set_tests_properties(cfm_ppc_to_m68k PROPERTIES ENVIRONMENT "${CFM_PPC_TO_M68K_ENV}" SKIP_RETURN_CODE 77 TIMEOUT 120)
	m68k_add_jit_variants(cfm_ppc_to_m68k test_cfm_ppc_to_m68k ${M68K_ROOT}/tests/ppc-cfm/call68k_main.s)
endif()

# Mixed Mode between PowerPC and 68K (task L5b): PowerPC code makes routine descriptors for 68K routines and calls them, and 68K code calls
# PowerPC routines and Toolbox traps, through cfm_mm68k.c over this engine and the real bridge routines of cfm_bridge.c, on the PowerPC
# harness. Run on both PowerPC cores of the harness: the interpreter and the translating one (DARLING_PPC_CORE, see below).
if (TARGET classic_image)
	add_library(classic_trapcall_host STATIC ${M68K_ROOT}/src/frameworks/Carbon/Classic/classic_trapcall.c)
	target_include_directories(classic_trapcall_host PUBLIC ${M68K_ROOT}/src/frameworks/Carbon/Classic
		PRIVATE $<TARGET_PROPERTY:classic_image,INCLUDE_DIRECTORIES>)
	target_compile_options(classic_trapcall_host PRIVATE -std=c11 -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion)
	add_dependencies(classic_trapcall_host classic_gen_tables)
	add_executable(test_classic_trap_name ${M68K_ROOT}/tests/m68k-classic/check_trap_name.c)
	target_compile_options(test_classic_trap_name PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
	target_link_libraries(test_classic_trap_name PRIVATE classic_trapcall_host)
	add_test(NAME classic_trap_name COMMAND test_classic_trap_name)
	add_executable(test_classic_trapcall_cache ${M68K_ROOT}/tests/m68k-classic/check_trapcall_cache.c)
	target_compile_options(test_classic_trapcall_cache PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
	target_link_libraries(test_classic_trapcall_cache PRIVATE classic_trapcall_host)
	add_test(NAME classic_trapcall_cache COMMAND test_classic_trapcall_cache)
	if (TARGET darling-ppc)
		add_executable(test_cfm_mixedmode68k ${M68K_ROOT}/tests/ppc-cfm/run_mm68k.c)
		target_compile_options(test_cfm_mixedmode68k PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
		target_link_libraries(test_cfm_mixedmode68k PRIVATE classic_trapcall_host cfm_pefrun cfm_m68k)
		foreach(core interpreter jit)
			add_test(NAME cfm_mixedmode68k_${core} COMMAND test_cfm_mixedmode68k)
			set_tests_properties(cfm_mixedmode68k_${core} PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120
				ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-m68k-elf>:$<TARGET_FILE_DIR:darling-ppc>;DARLING_PPC_CORE=${core}")
			m68k_add_jit_variants(cfm_mixedmode68k_${core} test_cfm_mixedmode68k)
		endforeach()
	endif()
endif()

# The engine through the host-library bridge of a 32-bit guest (the description emu/hostlib/m68k.hostlib), with no guest,
# like the X11 and callback tests of the bridge, which run where the bridge's host call is the aarch64 one.
if (DARLING_EMU_GUESTS AND NOT DARLING_EMU_COMPAT32)
	set(MLDR_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../..)
	set(hostlib_sources ${MLDR_EMU_HOSTLIB_SOURCES})
	list(TRANSFORM hostlib_sources PREPEND ${MLDR_DIR}/)
	add_executable(mldr_m68k_hostlib_test ${M68K_ROOT}/tests/mldr/m68k_hostlib.c
		${MLDR_DIR}/emu/emu_x11_thunks.c ${MLDR_DIR}/emu/emu_dlsym32.c ${MLDR_DIR}/emu/emu_dlsym32_sigs.c
		${MLDR_DIR}/emu/emu_dlsym32_gl_sigs.c ${MLDR_DIR}/emu/emu_aapcs64_invoke.S ${MLDR_DIR}/emu/emu_guest_alloc32.c
		${MLDR_DIR}/emu/emu_hostobj32.c ${MLDR_DIR}/emu/emu_x11_layout.c ${MLDR_DIR}/emu/emu_lowheap32.c
		${hostlib_sources})
	target_include_directories(mldr_m68k_hostlib_test PRIVATE ${MLDR_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
	target_compile_definitions(mldr_m68k_hostlib_test PRIVATE M68K_SO="$<TARGET_FILE:darling-m68k-elf>")
	target_compile_options(mldr_m68k_hostlib_test PRIVATE -pthread)
	target_link_options(mldr_m68k_hostlib_test PRIVATE -pthread -Wl,--dynamic-list=${MLDR_DIR}/emu/lowheap.dynlist)
	target_link_libraries(mldr_m68k_hostlib_test PRIVATE ${CMAKE_DL_LIBS})
	add_dependencies(mldr_m68k_hostlib_test darling-m68k-elf)
	add_test(NAME mldr_m68k_hostlib COMMAND mldr_m68k_hostlib_test)
	set_tests_properties(mldr_m68k_hostlib PROPERTIES SKIP_RETURN_CODE 77)
	m68k_add_jit_variants(mldr_m68k_hostlib mldr_m68k_hostlib_test)
endif()

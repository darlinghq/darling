# SPDX-License-Identifier: GPL-3.0-only
# The classic 68k image builder (plan task L2) and its host tests, run with ctest. They are built with the build
# machine's compiler and need no Darling build. The generated tables (trap numbers, low-memory addresses) come from
# tools/classic-gen, which needs Python 3 with PyYAML and the Multiversal submodule (src/external/multiversal). Without the
# submodule a placeholder test reports the skip (exit 77); with it, a missing Python or PyYAML stops the configure.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	cmake_minimum_required(VERSION 3.16)
	project(classic-image C CXX)
	enable_testing()
endif()
# The repository root is found from this file, so that a small project can include this directory (the 68k engine's tests do).
get_filename_component(CLASSIC_ROOT ${CMAKE_CURRENT_LIST_DIR}/../../../.. ABSOLUTE)
include(${CLASSIC_ROOT}/cmake/write_if_different.cmake)

set(CLASSIC_DEFS ${CLASSIC_ROOT}/src/external/multiversal/defs)
if(NOT EXISTS ${CLASSIC_DEFS})
	message(STATUS "classic image builder: skipped, the Multiversal submodule (src/external/multiversal) is not checked out")
	add_test(NAME classic_image COMMAND sh -c "echo 'skipped: the Multiversal submodule src/external/multiversal is not checked out'; exit 77")
	set_tests_properties(classic_image PROPERTIES SKIP_RETURN_CODE 77)
	return()
endif()
# With the submodule present the tables are required: no test may disappear because a tool is missing.
find_package(Python3 COMPONENTS Interpreter)
if(NOT Python3_Interpreter_FOUND)
	message(FATAL_ERROR "classic image builder: Python 3 is needed to run tools/classic-gen (the Multiversal submodule is checked out)")
endif()
execute_process(COMMAND ${Python3_EXECUTABLE} -I -c "import yaml" RESULT_VARIABLE CLASSIC_NO_YAML OUTPUT_QUIET ERROR_QUIET)
if(CLASSIC_NO_YAML)
	message(FATAL_ERROR "classic image builder: PyYAML is needed to run tools/classic-gen (pip install pyyaml, or the python3-yaml package)")
endif()

if(CMAKE_VERSION VERSION_GREATER_EQUAL "3.19")
	add_custom_target(classic_host_tests)
	function(_classic_collect_host_tests)
		get_property(_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
		foreach(_t IN LISTS _targets)
			get_target_property(_type ${_t} TYPE)
			if(_type MATCHES "^(EXECUTABLE|SHARED_LIBRARY|STATIC_LIBRARY)$")
				add_dependencies(classic_host_tests ${_t})
			endif()
		endforeach()
	endfunction()
	cmake_language(DEFER CALL _classic_collect_host_tests)
endif()

set(CLASSIC_GEN_DIR ${CMAKE_CURRENT_BINARY_DIR}/gen)
set(CLASSIC_GEN_HEADERS ${CLASSIC_GEN_DIR}/classic_traps.h ${CLASSIC_GEN_DIR}/classic_lowmem.h
	${CLASSIC_GEN_DIR}/classic_layouts.h ${CLASSIC_GEN_DIR}/classic_procinfo.h)
set(CLASSIC_CFM68K_MARSHAL_HEADER ${CLASSIC_GEN_DIR}/classic_cfm68k_marshal.h)
set(CLASSIC_EXTRA_DEFS ${CLASSIC_ROOT}/tools/classic-gen/classic-lowmem.yaml)
# The Component Manager calls, which Multiversal lacks.
set(CLASSIC_COMPONENTS_DEFS ${CLASSIC_ROOT}/tools/classic-gen/components-extra.yaml)
# The calls of _AppearanceDispatch, which Multiversal lacks (one more --extra-defs).
set(CLASSIC_APPEARANCE_DEFS ${CLASSIC_ROOT}/tools/classic-gen/appearance-dispatch.yaml)
# The Movie Toolbox calls that Multiversal lacks.
set(CLASSIC_QUICKTIME_DEFS ${CLASSIC_ROOT}/tools/classic-gen/quicktime-extra.yaml)
# The AppearanceLib and NavigationLib imports, declared in-tree (Multiversal's schema): a second and third --defs, each generated into
# its own header (classic_<name before the dash>_imports.h).
set(CLASSIC_IMPORT_DEFS ${CLASSIC_ROOT}/tools/classic-gen/appearance-101.yaml ${CLASSIC_ROOT}/tools/classic-gen/navigation-10.yaml)
set(CLASSIC_APPEARANCE_IMPORTS_HEADER ${CLASSIC_GEN_DIR}/classic_appearance_imports.h)
set(CLASSIC_NAVIGATION_IMPORTS_HEADER ${CLASSIC_GEN_DIR}/classic_navigation_imports.h)
file(GLOB CLASSIC_DEFS_FILES ${CLASSIC_DEFS}/*.yaml)
set(CLASSIC_GEN_TOOL ${CLASSIC_ROOT}/tools/classic-gen/gen.py ${CLASSIC_ROOT}/tools/classic-gen/layout.py
	${CLASSIC_ROOT}/tools/classic-gen/glue.py ${CLASSIC_ROOT}/tools/classic-gen/cfm68k.py)
# The Darling headers that declare the functions the glue calls, for the ppc check of the glue (see below).
set(CLASSIC_DARLING_HEADERS CarbonCore/MacMemory.h CarbonCore/Resources.h CarbonCore/Files.h
	CarbonSound/Sound.h HIToolbox/Events.h HIToolbox/Appearance.h HIToolbox/HITheme.h QD/QD.h classic_gestalt.h
	classic_mem.h classic_events.h classic_grafport.h
	CarbonCore/ToolUtils.h CarbonCore/FixMath.h CarbonCore/TextUtils.h HIServices/Icons.h HIServices/Processes.h HIToolbox/Menus.h HIToolbox/MacWindows.h HIToolbox/TextEdit.h HIToolbox/Dialogs.h HIToolbox/Controls.h HIToolbox/Help.h classic_init.h classic_menus.h classic_scrap.h classic_qdprocs.h classic_stdfile.h classic_print.h classic_files.h classic_adb.h classic_vbl.h classic_sound.h classic_pack6.h classic_diskinit.h classic_nav.h CarbonCore/StringCompare.h QuickTime/QuickTime.h classic_windows.h classic_lists.h AE/AE.h CarbonCore/Aliases.h CarbonCore/Folders.h HIToolbox/Drag.h HIToolbox/Lists.h CommonPanels/ColorPicker.h classic_time.h classic_tmgr.h classic_notify.h HIToolbox/Notification.h classic_components.h classic_procs.h CarbonCore/Script.h CarbonCore/DateTimeUtils.h CarbonCore/NumberFormatting.h CarbonCore/OSUtils.h)  # the functions the glue calls that the classic layer itself serves
set(CLASSIC_CHECK_HEADER_ARGS "")
foreach(h IN LISTS CLASSIC_DARLING_HEADERS)
	list(APPEND CLASSIC_CHECK_HEADER_ARGS --check-header ${h})
endforeach()
add_custom_command(OUTPUT ${CLASSIC_GEN_HEADERS} ${CLASSIC_CFM68K_MARSHAL_HEADER} ${CLASSIC_APPEARANCE_IMPORTS_HEADER} ${CLASSIC_NAVIGATION_IMPORTS_HEADER} ${CLASSIC_GEN_DIR}/GUESS.tsv
		${CLASSIC_GEN_DIR}/classic_glue_gen.c ${CLASSIC_GEN_DIR}/classic_glue_check.c ${CLASSIC_GEN_DIR}/classic_glue_mocks.c
	COMMAND ${Python3_EXECUTABLE} -I ${CLASSIC_ROOT}/tools/classic-gen/gen.py --defs ${CLASSIC_DEFS} --extra-defs ${CLASSIC_EXTRA_DEFS} --extra-defs ${CLASSIC_COMPONENTS_DEFS} --extra-defs ${CLASSIC_ROOT}/tools/classic-gen/device-manager-extra.yaml --extra-defs ${CLASSIC_ROOT}/tools/classic-gen/sound-extra.yaml --extra-defs ${CLASSIC_APPEARANCE_DEFS} --extra-defs ${CLASSIC_QUICKTIME_DEFS} --defs ${CLASSIC_ROOT}/tools/classic-gen/appearance-101.yaml --defs ${CLASSIC_ROOT}/tools/classic-gen/navigation-10.yaml
		--out ${CLASSIC_GEN_DIR} --mapping ${CMAKE_CURRENT_SOURCE_DIR}/trap-status.tsv
		--glue ${CLASSIC_GEN_DIR}/classic_glue_gen.c --check ${CLASSIC_GEN_DIR}/classic_glue_check.c
		--mocks ${CLASSIC_GEN_DIR}/classic_glue_mocks.c ${CLASSIC_CHECK_HEADER_ARGS}
	DEPENDS ${CLASSIC_GEN_TOOL} ${CLASSIC_EXTRA_DEFS} ${CLASSIC_COMPONENTS_DEFS} ${CLASSIC_ROOT}/tools/classic-gen/sound-extra.yaml ${CLASSIC_APPEARANCE_DEFS} ${CLASSIC_QUICKTIME_DEFS}
		${CMAKE_CURRENT_SOURCE_DIR}/trap-status.tsv ${CLASSIC_DEFS_FILES} ${CLASSIC_IMPORT_DEFS}
	COMMENT "classic-gen: trap and low-memory tables"
	VERBATIM)
add_custom_target(classic_gen_tables DEPENDS ${CLASSIC_GEN_HEADERS} ${CLASSIC_CFM68K_MARSHAL_HEADER} ${CLASSIC_APPEARANCE_IMPORTS_HEADER} ${CLASSIC_NAVIGATION_IMPORTS_HEADER} ${CLASSIC_GEN_DIR}/GUESS.tsv
	${CLASSIC_GEN_DIR}/classic_glue_gen.c ${CLASSIC_GEN_DIR}/classic_glue_check.c ${CLASSIC_GEN_DIR}/classic_glue_mocks.c)
set_source_files_properties(${CLASSIC_GEN_HEADERS} ${CLASSIC_GEN_DIR}/classic_glue_gen.c ${CLASSIC_GEN_DIR}/classic_glue_mocks.c ${CLASSIC_CFM68K_MARSHAL_HEADER} ${CLASSIC_APPEARANCE_IMPORTS_HEADER} ${CLASSIC_NAVIGATION_IMPORTS_HEADER} PROPERTIES GENERATED TRUE)

add_library(classic_cfm68k_marshal INTERFACE)
add_dependencies(classic_cfm68k_marshal classic_gen_tables)
target_include_directories(classic_cfm68k_marshal INTERFACE ${CLASSIC_GEN_DIR})
target_compile_definitions(classic_cfm68k_marshal INTERFACE CLASSIC_HAVE_CFM68K_MARSHAL=1)

add_library(classic_image STATIC classic_image.c classic_addressing.c classic_lowmem.c classic_traps.c classic_trapcall.c classic_trace.c classic_kind.c classic_cfm68k.c classic_world.c classic_trapaddr.c classic_segload.c classic_lm.c classic_rfork.c ${CLASSIC_GEN_HEADERS})
add_dependencies(classic_image classic_gen_tables)
set_target_properties(classic_image PROPERTIES POSITION_INDEPENDENT_CODE ON)  # for test_classic_components_high, as in classic_glue
target_include_directories(classic_image PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} PRIVATE ${CLASSIC_GEN_DIR})
target_compile_options(classic_image PRIVATE -std=c11 -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion)

set(CLASSIC_TESTS ${CLASSIC_ROOT}/tests/m68k-classic)
foreach(check lowmem traps kind cfm68k_app world trapaddr lm addressing rfork)
	add_executable(test_classic_${check} ${CLASSIC_TESTS}/check_${check}.c)
	target_compile_options(test_classic_${check} PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
	target_include_directories(test_classic_${check} PRIVATE ${CLASSIC_TESTS})
	target_link_libraries(test_classic_${check} PRIVATE classic_image)
	add_test(NAME classic_${check} COMMAND test_classic_${check})
endforeach()

# CarbonCore's RelString and EqualString (StringCompare.cpp) built for the host, against the answers of macOS 26.1.
add_executable(test_classic_relstring ${CLASSIC_TESTS}/check_relstring.cpp
	${CLASSIC_ROOT}/src/frameworks/CoreServices/src/CarbonCore/StringCompare.cpp)
# The Mac headers are replaced by relstring-shim/ (the file is built for the 32-bit Mac model, __LP64__ 0, which only the
# types see), and TextUtilsInternal.h is found beside the source.
target_include_directories(test_classic_relstring PRIVATE ${CLASSIC_TESTS}/relstring-shim)
target_compile_options(test_classic_relstring PRIVATE -U__LP64__ -D__LP64__=0 -Wno-builtin-macro-redefined)
target_compile_definitions(test_classic_relstring PRIVATE RELSTRING_DATA="${CLASSIC_TESTS}/relstring-macos26.txt")
add_test(NAME classic_relstring COMMAND test_classic_relstring)

# The bytes of the 68k trap dispatcher embedded in classic_dispatch_code.h are what the assembler makes of
# classic_dispatch.s (skipped, exit 77, without the m68k-elf binutils of tools/m68k-toolchain).
add_test(NAME classic_dispatch_array COMMAND ${Python3_EXECUTABLE} -I ${CLASSIC_ROOT}/tools/classic-dispatch/regen.py --check)
set_tests_properties(classic_dispatch_array PROPERTIES SKIP_RETURN_CODE 77)

# The committed bytes of the CFM-68K fixture (tests/m68k-classic/cfm68k/prebuilt, which CI loads because it has no m68k-elf
# binutils) still match the sources they were assembled from.
add_test(NAME classic_cfm68k_prebuilt COMMAND ${Python3_EXECUTABLE} -I ${CLASSIC_ROOT}/tests/m68k-classic/cfm68k/check_prebuilt.py)
# The no-import variant of the fixture container (what the loader tests prepare) is still the original minus its imports.
add_test(NAME classic_cfm68k_noimports COMMAND ${Python3_EXECUTABLE} -B -I ${CLASSIC_ROOT}/tests/m68k-classic/cfm68k/check_noimports.py)
# The checker of the fixture's run through the launcher (tests/m68k-classic/cfm68k/run.sh, run by hand per host) fails on a wrong status,
# a missing "main returned" line and a trace that does not name BitXor, Gestalt and LoadSeg.
add_test(NAME classic_cfm68k_run_check COMMAND ${Python3_EXECUTABLE} -B -I ${CLASSIC_ROOT}/tests/m68k-classic/cfm68k/check_result.py --self-test)
# The checkers of the Time Manager and Notification Manager fixtures (tm1, nm1: run by hand per host, like vbl1) fail on each wrong value of their result record.
add_test(NAME classic_tm1_check COMMAND ${Python3_EXECUTABLE} -B -I ${CLASSIC_ROOT}/tests/m68k-classic/tm1/check_result.py --self-test)
add_test(NAME classic_nm1_check COMMAND ${Python3_EXECUTABLE} -B -I ${CLASSIC_ROOT}/tests/m68k-classic/nm1/check_result.py --self-test)

# The generated trap glue (plan task G2): the glue of the traps trap-status.tsv serves with a Darling function. It calls
# those functions by name and leaves them undefined; the tests link mocks, the ppc slice links Carbon.
# classic_glue_mocks.c holds weak stand-ins of every Darling function the glue calls (a test's own definition replaces one), and the
# record of the last call they made (classic_mock_last), for the tests that run 68k code through the glue (check_glue_68k.c).
add_library(classic_glue STATIC classic_glue.c classic_adb.c classic_callback.c classic_callable.c classic_gestalt.c classic_events.c classic_strings.c classic_fixconv.c classic_toolutil.c ${CLASSIC_GEN_DIR}/classic_glue_gen.c
	classic_components.c ${CLASSIC_TESTS}/component_mocks.c ${CLASSIC_TESTS}/vbl_mocks.c ${CLASSIC_GEN_DIR}/classic_glue_mocks.c)
add_dependencies(classic_glue classic_gen_tables)
set_target_properties(classic_glue PROPERTIES POSITION_INDEPENDENT_CODE ON)
# -pthread, not find_package(Threads): see src/libpef/tests/CMakeLists.txt (FindThreads can fail under the Darwin target flags).
target_compile_options(classic_glue PUBLIC -pthread)
target_link_options(classic_glue PUBLIC -pthread)
if(APPLE)
	# Mach-O's linker takes a weak reference that nothing defines only by name: classic_callable.c's, which is NULL in a test without the hook
	target_link_options(classic_glue PUBLIC -Wl,-U,__MixedModeSetCallableHook)
	# The same for the other weak references of the glue's sources, which are used only when they are not NULL (classic_toolutil.c: the driver calls;
	# classic_files.c: the floppy; classic_menus.c and classic_windows.c: the desk accessories; classic_events.c: the menu bar). A test that does not link
	# the file that defines them has them at 0, as on Linux, where the linker leaves an undefined weak symbol alone. For every target made after this line, not
	# only for classic_glue's users (whose programs get the list from the library, INTERFACE): test_classic_events, _time and _glue_m1 compile classic_events.c and the glue themselves.
	set(CLASSIC_WEAK_REFS -Wl,-U,_classic_driver_install -Wl,-U,_classic_driver_remove -Wl,-U,_classic_driver_open_named -Wl,-U,_classic_driver_has_ref -Wl,-U,_classic_driver_close -Wl,-U,_classic_driver_dispatch -Wl,-U,_classic_floppy_empty_drive -Wl,-U,_classic_desk_menu_selection -Wl,-U,_classic_desk_click -Wl,-U,_classic_desk_close -Wl,-U,_classic_desk_edit -Wl,-U,_classic_desk_event -Wl,-U,_classic_desk_menu -Wl,-U,_classic_desk_open -Wl,-U,_classic_desk_task -Wl,-U,_classic_desk_window -Wl,-U,_classic_scrap_refresh -Wl,-U,_HideMenuBar -Wl,-U,_ShowMenuBar)
	target_link_options(classic_glue INTERFACE ${CLASSIC_WEAK_REFS})
	add_link_options(${CLASSIC_WEAK_REFS})
endif()
target_link_libraries(classic_glue PUBLIC classic_image ${CMAKE_DL_LIBS})
target_include_directories(classic_glue PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} PRIVATE ${CLASSIC_ROOT}/src/startup/mldr/emu/m68k)
target_compile_options(classic_glue PRIVATE -std=c11 -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion)
add_executable(test_classic_glue_m1 ${CLASSIC_TESTS}/check_glue_m1.c)
target_include_directories(test_classic_glue_m1 PRIVATE ${CLASSIC_TESTS})
target_link_libraries(test_classic_glue_m1 PRIVATE classic_glue)
add_test(NAME classic_glue_m1 COMMAND test_classic_glue_m1)
add_executable(test_classic_glue_serve ${CLASSIC_TESTS}/check_glue_serve.c)
target_include_directories(test_classic_glue_serve PRIVATE ${CLASSIC_TESTS})
target_link_libraries(test_classic_glue_serve PRIVATE classic_glue)
add_test(NAME classic_glue_serve COMMAND test_classic_glue_serve)
add_executable(test_classic_callback ${CLASSIC_TESTS}/check_callback.c)
target_include_directories(test_classic_callback PRIVATE ${CLASSIC_TESTS})
target_link_libraries(test_classic_callback PRIVATE classic_glue)
add_test(NAME classic_callback COMMAND test_classic_callback)
add_executable(test_classic_gestalt ${CLASSIC_TESTS}/check_gestalt.c)
target_include_directories(test_classic_gestalt PRIVATE ${CLASSIC_TESTS})
target_link_libraries(test_classic_gestalt PRIVATE classic_glue)
add_test(NAME classic_gestalt COMMAND test_classic_gestalt)
add_executable(test_classic_strings ${CLASSIC_TESTS}/check_strings.c)
target_include_directories(test_classic_strings PRIVATE ${CLASSIC_TESTS})
target_link_libraries(test_classic_strings PRIVATE classic_glue)
add_test(NAME classic_strings COMMAND test_classic_strings)
add_executable(test_classic_toolutil ${CLASSIC_TESTS}/check_toolutil.c)
target_include_directories(test_classic_toolutil PRIVATE ${CLASSIC_TESTS})
target_link_libraries(test_classic_toolutil PRIVATE classic_glue)
add_test(NAME classic_toolutil COMMAND test_classic_toolutil)

# The Toolbox calls with 68k procedures (classic_procs.c) on mocks of Darling's functions and of the engine.
add_executable(test_classic_procs ${CLASSIC_TESTS}/check_procs.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_procs.c
	${CMAKE_CURRENT_SOURCE_DIR}/classic_callback.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_callable.c)
target_compile_definitions(test_classic_procs PRIVATE CLASSIC_LATE_BIND)
target_compile_options(test_classic_procs PRIVATE -std=c11 -Wall -Wextra -pthread)
target_link_options(test_classic_procs PRIVATE -pthread)
target_include_directories(test_classic_procs PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME classic_procs COMMAND test_classic_procs)

# The same generator over the lines of trap-status.tsv that serve the classic Event Manager (plan task T7) and Delay (plan task
# T5c, which shares the Ticks offset), copied unchanged, so that its tests link only the mocks of these and not those of every other trap.
set(CLASSIC_EVENT_TRAPS GetKeys Button StillDown WaitMouseUp GetMouse TickCount SystemTask SystemClick SystemEdit OpenDeskAcc KeyTranslate
	PostEvent GetOSEvent OSEventAvail FlushEvents Delay)
set(CLASSIC_EVENTS_DIR ${CMAKE_CURRENT_BINARY_DIR}/gen-events)
file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/trap-status.tsv CLASSIC_STATUS_LINES)
set(CLASSIC_EVENTS_MAPPING "")
foreach(line IN LISTS CLASSIC_STATUS_LINES)
	string(REGEX MATCH "^([A-Za-z0-9_]+)\t" matched "${line}")
	if(matched AND CMAKE_MATCH_1 IN_LIST CLASSIC_EVENT_TRAPS)
		string(APPEND CLASSIC_EVENTS_MAPPING "${line}\n")
		list(REMOVE_ITEM CLASSIC_EVENT_TRAPS ${CMAKE_MATCH_1})
	endif()
endforeach()
if(CLASSIC_EVENT_TRAPS)
	message(FATAL_ERROR "trap-status.tsv has no line for: ${CLASSIC_EVENT_TRAPS}")
endif()
darling_write_if_different(${CLASSIC_EVENTS_DIR}/trap-status.tsv "${CLASSIC_EVENTS_MAPPING}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/trap-status.tsv)
add_custom_command(OUTPUT ${CLASSIC_EVENTS_DIR}/classic_glue_gen.c
	COMMAND ${Python3_EXECUTABLE} -I ${CLASSIC_ROOT}/tools/classic-gen/gen.py --defs ${CLASSIC_DEFS}
		--out ${CLASSIC_EVENTS_DIR} --mapping ${CLASSIC_EVENTS_DIR}/trap-status.tsv --glue ${CLASSIC_EVENTS_DIR}/classic_glue_gen.c
	DEPENDS ${CLASSIC_GEN_TOOL} ${CLASSIC_EVENTS_DIR}/trap-status.tsv ${CLASSIC_DEFS_FILES}
	COMMENT "classic-gen: glue of the Event Manager traps"
	VERBATIM)
add_library(classic_glue_events STATIC classic_glue.c classic_events.c classic_time.c ${CLASSIC_EVENTS_DIR}/classic_glue_gen.c)
target_link_libraries(classic_glue_events PUBLIC classic_image)
target_include_directories(classic_glue_events PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} PRIVATE ${CLASSIC_ROOT}/src/startup/mldr/emu/m68k)
target_compile_options(classic_glue_events PRIVATE -std=c11 -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion)
add_executable(test_classic_events ${CLASSIC_TESTS}/check_events.c ${CLASSIC_TESTS}/asking_stubs.c)
target_include_directories(test_classic_events PRIVATE ${CLASSIC_TESTS})
target_link_libraries(test_classic_events PRIVATE classic_glue_events)
add_test(NAME classic_events COMMAND test_classic_events)
add_executable(test_classic_time ${CLASSIC_TESTS}/check_time.c ${CLASSIC_TESTS}/asking_stubs.c)
target_include_directories(test_classic_time PRIVATE ${CLASSIC_TESTS})
target_link_libraries(test_classic_time PRIVATE classic_glue_events)
add_test(NAME classic_time COMMAND test_classic_time)
add_executable(test_classic_callable ${CLASSIC_TESTS}/check_callable.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_callable.c)
target_include_directories(test_classic_callable PRIVATE ${CLASSIC_TESTS} ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(test_classic_callable PRIVATE -Wall -Wextra -Wpedantic)
# -pthread, not find_package(Threads): see src/libpef/tests/CMakeLists.txt (FindThreads fails under the Darwin target flags).
target_compile_options(test_classic_callable PRIVATE -pthread)
target_link_options(test_classic_callable PRIVATE -pthread)
target_link_libraries(test_classic_callable PRIVATE ${CMAKE_DL_LIBS})
add_test(NAME classic_callable COMMAND test_classic_callable)

# The same generator over a mapping that picks one trap per stack-slot class (tests/m68k-classic/glue-classes.tsv).
set(CLASSIC_CLASSES_DIR ${CMAKE_CURRENT_BINARY_DIR}/gen-classes)
add_custom_command(OUTPUT ${CLASSIC_CLASSES_DIR}/classic_glue_gen.c
	COMMAND ${Python3_EXECUTABLE} -I ${CLASSIC_ROOT}/tools/classic-gen/gen.py --defs ${CLASSIC_DEFS}
		--out ${CLASSIC_CLASSES_DIR} --mapping ${CLASSIC_TESTS}/glue-classes.tsv
		--glue ${CLASSIC_CLASSES_DIR}/classic_glue_gen.c
	DEPENDS ${CLASSIC_GEN_TOOL} ${CLASSIC_TESTS}/glue-classes.tsv ${CLASSIC_DEFS_FILES}
	COMMENT "classic-gen: glue of the stack-slot class traps"
	VERBATIM)
add_library(classic_glue_classes STATIC classic_glue.c ${CLASSIC_CLASSES_DIR}/classic_glue_gen.c)
target_include_directories(classic_glue_classes PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(classic_glue_classes PRIVATE -std=c11 -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion)
add_executable(test_classic_glue_classes ${CLASSIC_TESTS}/check_glue_classes.c)
target_include_directories(test_classic_glue_classes PRIVATE ${CLASSIC_TESTS})
target_link_libraries(test_classic_glue_classes PRIVATE classic_glue_classes)
add_test(NAME classic_glue_classes COMMAND test_classic_glue_classes)

# The check of the glue against Darling's own headers (generated beside the glue): it holds _Static_asserts on the offsets
# of the translated parameter block fields and on the size and signedness of every argument and result of the Darling
# functions the glue calls, and compiles only if Darling's declarations are what the glue assumes. It needs the ppc
# toolchain and the include path of the ppc slices, so it is a test only when CLASSIC_PPC_GCC and CLASSIC_PPC_FLAGS are set:
#   -DCLASSIC_PPC_GCC=<toolchain>/bin/powerpc-apple-darwin8-gcc
#   -DCLASSIC_PPC_FLAGS="-mcpu=G3;-nostdinc;-isystem;<gcc -print-file-name=include>;-isystem;<repo>/cmake/ppc/include;
#     -include;<repo>/cmake/ppc/darling-gcc-compat.h;-I<repo>/framework-include;-I<repo>/src/frameworks/CoreServices/include;
#     ...the include directories of the other frameworks the headers above come from, CoreFoundation's, the SDK's..."
# (cmake/darling_ppc.cmake has the flags of a ppc slice; a full Darling configure has all the include directories.)
set(CLASSIC_PPC_GCC "" CACHE FILEPATH "powerpc-apple-darwin8-gcc, to compile the check of the glue against Darling's headers")
set(CLASSIC_PPC_FLAGS "" CACHE STRING "compile flags of a ppc slice, with the include paths of Darling's headers")
if(CLASSIC_PPC_GCC)
	add_test(NAME classic_glue_ppc_check
		COMMAND ${CLASSIC_PPC_GCC} -fsyntax-only -std=gnu11 ${CLASSIC_PPC_FLAGS} -I${CMAKE_CURRENT_SOURCE_DIR} ${CLASSIC_GEN_DIR}/classic_glue_check.c)
endif()

# The table of heap blocks of the classic Memory Manager (plan task M3s).
add_library(classic_blocks STATIC classic_blocks.c)
target_include_directories(classic_blocks PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(classic_blocks PRIVATE -std=c11 -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion)
add_executable(test_classic_blocks ${CLASSIC_TESTS}/check_blocks.c)
target_include_directories(test_classic_blocks PRIVATE ${CLASSIC_TESTS})
target_link_libraries(test_classic_blocks PRIVATE classic_image)  # the test includes classic_blocks.c itself
add_test(NAME classic_blocks COMMAND test_classic_blocks)

# The application zone of a 24-bit application (classic_zone.h), on its own so that its test links nothing else.
add_library(classic_zone STATIC classic_zone.c)
target_include_directories(classic_zone PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(classic_zone PRIVATE -std=c11 -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion)
if (CLASSIC_ZONE_CHECK)  # the option of LaunchCFMApp
	target_compile_definitions(classic_zone PUBLIC CLASSIC_ZONE_CHECK)
endif ()
add_executable(test_classic_zone ${CLASSIC_TESTS}/check_zone.c)
target_compile_options(test_classic_zone PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_classic_zone PRIVATE ${CLASSIC_TESTS})
target_link_libraries(test_classic_zone PRIVATE classic_zone classic_image pthread)
add_test(NAME classic_zone COMMAND test_classic_zone)
set_tests_properties(classic_zone PROPERTIES TIMEOUT 120)

# The decoder of classic QuickDraw region data (QD's QDClassicRegion.h).
add_executable(test_classic_region ${CLASSIC_TESTS}/check_classic_region.c)
target_compile_options(test_classic_region PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_classic_region PRIVATE ${CLASSIC_ROOT}/src/frameworks/ApplicationServices/QD/src)
add_test(NAME classic_region COMMAND test_classic_region)

# The Memory Manager over the SIZE partition and the low-memory mirror (plan task M3s), on a mock of the Carbon calls.
add_library(classic_mem STATIC classic_mem.c classic_ppcmem.c classic_zone.c classic_reshandle.c classic_mirror.c classic_menus.c classic_menus_record.c classic_scrap.c)
target_include_directories(classic_mem PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(classic_mem PRIVATE -std=c11 -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion)
target_link_libraries(classic_mem PUBLIC classic_blocks classic_image classic_glue classic_grafport)
if (CLASSIC_ZONE_CHECK)
	target_compile_definitions(classic_mem PUBLIC CLASSIC_ZONE_CHECK)
endif ()

# Shadow GrafPort and CGrafPort manager (plan task T1a).
add_library(classic_grafport STATIC classic_grafport.c classic_grafport_traps.c classic_grafport_sync.c classic_qdprocs.c)
target_include_directories(classic_grafport PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(classic_grafport PRIVATE -std=c11 -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion)
target_link_libraries(classic_grafport PUBLIC classic_image classic_glue)
# The menu color information table of HIToolbox, the logic on the array of entries.
add_executable(test_classic_menu_colors ${CLASSIC_TESTS}/check_menu_colors.c)
target_include_directories(test_classic_menu_colors PRIVATE ${CLASSIC_TESTS} ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../HIToolbox/src)
target_compile_options(test_classic_menu_colors PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
add_test(NAME classic_menu_colors COMMAND test_classic_menu_colors)

foreach(check mem mem24 ppcmem memfam resmem mirror grafport menus qdprocs)
	add_executable(test_classic_${check} ${CLASSIC_TESTS}/check_${check}.c)
	target_include_directories(test_classic_${check} PRIVATE ${CLASSIC_TESTS})
	target_link_libraries(test_classic_${check} PRIVATE classic_mem)
	add_test(NAME classic_${check} COMMAND test_classic_${check})
endforeach()

# The launcher's core (LaunchCFMApp), for its host with guest memory. In a combined configure cfm_front already exists
# (src/libpef/tests, without cfm_classic_stub).
set(CLASSIC_CFM_DIR ${CLASSIC_ROOT}/src/frameworks/Carbon/LaunchCFMApp)
if(NOT TARGET cfm_front)
	# This directory configured on its own: the launcher's core comes from src/libpef/tests, as in the main build
	add_subdirectory(${CLASSIC_ROOT}/src/libpef/tests ${CMAKE_CURRENT_BINARY_DIR}/pef-tests)
endif()
set(CLASSIC_CFM_LIB cfm_front)

# The same test with guest memory in a window at another host address, as macOS always runs it (tests/ppc-cfm/cfm_low_probe.h)
function(classic_window_test check)
	if(NOT APPLE)
		add_test(NAME classic_${check}_window COMMAND test_classic_${check})
		set_tests_properties(classic_${check}_window PROPERTIES TIMEOUT 60 ENVIRONMENT "CLASSIC_TEST_WINDOW=1")
	endif()
endfunction()

# The Standard File Package (classic_stdfile.c) on mocks of Navigation Services and of the file calls it makes: the records it fills in, the file filter,
# the type list, the dialog hook and a cancel. The source is compiled as it is in LaunchCFMApp, where Carbon's functions are found by name at run time.
add_executable(test_classic_stdfile ${CLASSIC_TESTS}/check_stdfile.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_stdfile.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_toolbox.c)
target_compile_definitions(test_classic_stdfile PRIVATE CLASSIC_LATE_BIND)
target_compile_options(test_classic_stdfile PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_classic_stdfile PRIVATE ${CLASSIC_TESTS})
target_link_libraries(test_classic_stdfile PRIVATE classic_mem)
add_test(NAME classic_stdfile COMMAND test_classic_stdfile)
# classic_nav.c is late bound wherever it is compiled (here, in classic_cfm68k_load and test_classic_mm), as in LaunchCFMApp.
set_source_files_properties(classic_nav.c PROPERTIES COMPILE_DEFINITIONS CLASSIC_LATE_BIND)
# Navigation Services for a CFM-68K program (classic_nav.c) on a mock of Darling's NavDisposeReply: the 68k records are smaller than Darling's, so the
# canaries after each guest record must stay, the defaults are 0xE4 and the saveFileName of Darling's reply is released.
add_executable(test_classic_nav ${CLASSIC_TESTS}/check_nav.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_nav.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_callback.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_callable.c)
target_compile_definitions(test_classic_nav PRIVATE CLASSIC_LATE_BIND)
target_compile_options(test_classic_nav PRIVATE -pthread)
target_link_options(test_classic_nav PRIVATE -pthread)
target_link_libraries(test_classic_nav PRIVATE ${CMAKE_DL_LIBS})
target_compile_options(test_classic_nav PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_classic_nav PRIVATE ${CLASSIC_TESTS} ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME classic_nav COMMAND test_classic_nav)
# The Printing Manager (classic_print.c) on mocks of PrintCore, Core Graphics and the classic QuickDraw's port calls: the TPrint record, the dialogs,
# a document of pages and the errors.
add_executable(test_classic_print ${CLASSIC_TESTS}/check_print.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_print.c)
target_compile_options(test_classic_print PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
target_include_directories(test_classic_print PRIVATE ${CLASSIC_TESTS})
target_link_libraries(test_classic_print PRIVATE classic_mem classic_image ${CLASSIC_CFM_LIB} m)
add_test(NAME classic_print COMMAND test_classic_print)
classic_window_test(print)
# The Component Manager trap (classic_components.c) through the generated glue.
add_executable(test_classic_components ${CLASSIC_TESTS}/check_components.c)
target_link_libraries(test_classic_components PRIVATE classic_glue)
# The component is given 68k procedures as 32-bit function pointers, as in the 32-bit launcher: link the test low.
set_target_properties(test_classic_components PROPERTIES POSITION_INDEPENDENT_CODE OFF)
target_link_options(test_classic_components PRIVATE -no-pie)
add_test(NAME classic_components COMMAND test_classic_components)
if(NOT APPLE)
	# and high, as macOS always links it, where a 32-bit parameter cannot name the functions
	add_executable(test_classic_components_high ${CLASSIC_TESTS}/check_components.c)
	target_compile_definitions(test_classic_components_high PRIVATE CLASSIC_TEST_HIGH)
	set_target_properties(test_classic_components_high PROPERTIES POSITION_INDEPENDENT_CODE ON)
	target_link_options(test_classic_components_high PRIVATE -pie)
	target_link_libraries(test_classic_components_high PRIVATE classic_glue)
	add_test(NAME classic_components_high COMMAND test_classic_components_high)
endif()
# The Disk Initialization Package (classic_diskinit.c), which needs nothing else:
add_executable(test_classic_diskinit ${CLASSIC_TESTS}/check_diskinit.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_diskinit.c)
target_compile_options(test_classic_diskinit PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_classic_diskinit PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME classic_diskinit COMMAND test_classic_diskinit)

# The International Utilities Package (classic_pack6.c) on mocks of the Resource Manager, the Memory Manager and the comparison functions of CarbonCore:
# dates and times from the 'itl0' and 'itl1' resources, the itl tables, and the handle checks. The source is compiled as it is in LaunchCFMApp.
add_executable(test_classic_pack6 ${CLASSIC_TESTS}/check_pack6.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_pack6.c)
target_compile_definitions(test_classic_pack6 PRIVATE CLASSIC_LATE_BIND CLASSIC_RESOURCES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/resources")
target_compile_options(test_classic_pack6 PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_classic_pack6 PRIVATE ${CLASSIC_TESTS})
target_link_libraries(test_classic_pack6 PRIVATE classic_mem)
add_test(NAME classic_pack6 COMMAND test_classic_pack6)
# The old-style and working directory File Manager calls (classic_files.c) on mocks of Darling's File Manager and on the classic layer's table of
# working directories.
add_executable(test_classic_files ${CLASSIC_TESTS}/check_files.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_files.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_sounddrv.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_video.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_toolbox.c)
target_compile_definitions(test_classic_files PRIVATE CLASSIC_LATE_BIND)
# the classic layer keeps 32-bit pointers in its records: a name buffer of its own has to be at an address below 4 GiB, as a static one is in a non-PIE program
target_link_options(test_classic_files PRIVATE -no-pie)
target_compile_options(test_classic_files PRIVATE -fno-pie)
target_compile_options(test_classic_files PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_classic_files PRIVATE ${CLASSIC_TESTS})
target_link_libraries(test_classic_files PRIVATE classic_mem ${CLASSIC_CFM_LIB})
add_test(NAME classic_files COMMAND test_classic_files)
classic_window_test(files)

# DRVR resources and Desk Manager dispatch on a synthetic driver resource and guest memory.
add_executable(test_classic_driver ${CLASSIC_TESTS}/check_driver.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_driver.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_floppy.c)
target_compile_options(test_classic_driver PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_classic_driver PRIVATE ${CLASSIC_TESTS} ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src/external/darling-dmg/include)
add_test(NAME classic_driver COMMAND test_classic_driver)
# The Disk Driver (classic_floppy.c) on tracks made by the test: good, damaged, missing and doubled sectors.
add_executable(test_classic_floppy ${CLASSIC_TESTS}/check_floppy.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_floppy.c)
target_compile_options(test_classic_floppy PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
target_include_directories(test_classic_floppy PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src/external/darling-dmg/include)
add_test(NAME classic_floppy COMMAND test_classic_floppy)
# The Sound Driver (classic_sounddrv.c): the synthesizers' records rendered and measured, the Device Manager calls and the volume, with the hardware ticked by hand.
add_executable(test_classic_sounddrv ${CLASSIC_TESTS}/check_sounddrv.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_sounddrv.c)
target_compile_options(test_classic_sounddrv PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
target_include_directories(test_classic_sounddrv PRIVATE ${CLASSIC_TESTS} ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(test_classic_sounddrv PRIVATE classic_mem m pthread)
add_test(NAME classic_sounddrv COMMAND test_classic_sounddrv)
set_tests_properties(classic_sounddrv PROPERTIES SKIP_RETURN_CODE 77)

# The _SoundDispatch calls that take a handle (classic_sound.c), over mocks of CarbonSound, the Memory Manager and the zone.
add_executable(test_classic_sound_dispatch ${CLASSIC_TESTS}/check_sound_dispatch.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_sound.c)
add_dependencies(test_classic_sound_dispatch classic_gen_tables)
target_compile_options(test_classic_sound_dispatch PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
target_include_directories(test_classic_sound_dispatch PRIVATE ${CLASSIC_TESTS} ${CMAKE_CURRENT_SOURCE_DIR} ${CLASSIC_GEN_DIR})
add_test(NAME classic_sound_dispatch COMMAND test_classic_sound_dispatch)
# Windows in the application's own storage (classic_windows.c) on mocks of Darling's Window Manager.
add_executable(test_classic_windows ${CLASSIC_TESTS}/check_windows.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_windows.c
	${CMAKE_CURRENT_SOURCE_DIR}/classic_idle_trace.c)
target_compile_definitions(test_classic_windows PRIVATE CLASSIC_LATE_BIND)
# the test makes the table's allocation fail, checks that the table's lock is held while it grows, and drives the idle-wait clock
target_link_options(test_classic_windows PRIVATE -pthread)
if(NOT APPLE)
	target_link_options(test_classic_windows PRIVATE -Wl,--wrap=realloc -Wl,--wrap=pthread_mutex_lock -Wl,--wrap=pthread_mutex_unlock -Wl,--wrap=gettimeofday -Wl,--wrap=clock_gettime)
endif()
target_compile_options(test_classic_windows PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_classic_windows PRIVATE ${CLASSIC_TESTS})
target_link_libraries(test_classic_windows PRIVATE classic_glue classic_grafport ${CLASSIC_CFM_LIB})
add_test(NAME classic_windows COMMAND test_classic_windows)
classic_window_test(windows)
# The code of 'WDEF', 'CDEF' and 'LDEF' resources on the real zone heap (tests/m68k-classic/toolbox_mocks.h), at base 0 and in a window.
add_executable(test_classic_code_resolve ${CLASSIC_TESTS}/check_code_resolve.c ${CLASSIC_TESTS}/toolbox_mocks.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_windows.c
	${CMAKE_CURRENT_SOURCE_DIR}/classic_controls.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_lists.c
	${CMAKE_CURRENT_SOURCE_DIR}/classic_idle_trace.c)
target_compile_definitions(test_classic_code_resolve PRIVATE CLASSIC_LATE_BIND _GNU_SOURCE)
target_compile_options(test_classic_code_resolve PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_link_options(test_classic_code_resolve PRIVATE -pthread)
target_include_directories(test_classic_code_resolve PRIVATE ${CLASSIC_TESTS})
target_link_libraries(test_classic_code_resolve PRIVATE classic_mem classic_glue classic_grafport ${CLASSIC_CFM_LIB})
add_test(NAME classic_code_resolve COMMAND test_classic_code_resolve)
set_tests_properties(classic_code_resolve PROPERTIES TIMEOUT 60)
classic_window_test(code_resolve)
# The handles that classic_menus.c reads and makes, on the same zone heap and mocks of Darling's Menu Manager.
add_executable(test_classic_menus_handles ${CLASSIC_TESTS}/check_menus_handles.c ${CLASSIC_TESTS}/toolbox_mocks.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_menus.c)
target_compile_definitions(test_classic_menus_handles PRIVATE CLASSIC_LATE_BIND _GNU_SOURCE)
target_compile_options(test_classic_menus_handles PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_link_options(test_classic_menus_handles PRIVATE -pthread)
target_include_directories(test_classic_menus_handles PRIVATE ${CLASSIC_TESTS})
target_link_libraries(test_classic_menus_handles PRIVATE classic_mem classic_glue classic_grafport ${CLASSIC_CFM_LIB})
add_test(NAME classic_menus_handles COMMAND test_classic_menus_handles)
set_tests_properties(classic_menus_handles PROPERTIES TIMEOUT 120)
classic_window_test(menus_handles)
# InitGraf, the global width table and ParamText (classic_init.c), on the same zone heap and mocks of Darling's QuickDraw.
add_executable(test_classic_init_handles ${CLASSIC_TESTS}/check_init_handles.c ${CLASSIC_TESTS}/toolbox_mocks.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_init.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_windows.c
	${CMAKE_CURRENT_SOURCE_DIR}/classic_idle_trace.c)
target_compile_definitions(test_classic_init_handles PRIVATE CLASSIC_LATE_BIND _GNU_SOURCE)
target_compile_options(test_classic_init_handles PRIVATE -std=c11 -Wall -Wextra -Wpedantic -fsanitize=address -fno-omit-frame-pointer)
target_link_options(test_classic_init_handles PRIVATE -pthread -fsanitize=address)
target_include_directories(test_classic_init_handles PRIVATE ${CLASSIC_TESTS})
target_link_libraries(test_classic_init_handles PRIVATE classic_mem classic_glue classic_grafport ${CLASSIC_CFM_LIB})
add_test(NAME classic_init_handles COMMAND test_classic_init_handles)
set_tests_properties(classic_init_handles PROPERTIES TIMEOUT 120)
classic_window_test(init_handles)
# PackBits and UnpackBits of a program with a zone (classic_qd_carbon.c), on the same zone heap.
add_executable(test_classic_qd_bits ${CLASSIC_TESTS}/check_qd_bits.c ${CLASSIC_TESTS}/toolbox_mocks.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_qd_carbon.c)
target_compile_definitions(test_classic_qd_bits PRIVATE CLASSIC_LATE_BIND _GNU_SOURCE)
target_compile_options(test_classic_qd_bits PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_link_options(test_classic_qd_bits PRIVATE -pthread)
target_include_directories(test_classic_qd_bits PRIVATE ${CLASSIC_TESTS})
target_link_libraries(test_classic_qd_bits PRIVATE classic_mem classic_glue classic_grafport ${CLASSIC_CFM_LIB})
add_test(NAME classic_qd_bits COMMAND test_classic_qd_bits)
set_tests_properties(classic_qd_bits PROPERTIES TIMEOUT 120)
classic_window_test(qd_bits)
# The main screen from Darling's GDevice and PixMap (classic_qd_carbon.c), as the host lays them out.
add_executable(test_classic_qd_screen ${CLASSIC_TESTS}/check_qd_screen.c ${CLASSIC_TESTS}/toolbox_mocks.c ${CMAKE_CURRENT_SOURCE_DIR}/classic_qd_carbon.c)
target_compile_definitions(test_classic_qd_screen PRIVATE CLASSIC_LATE_BIND _GNU_SOURCE)
target_compile_options(test_classic_qd_screen PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_link_options(test_classic_qd_screen PRIVATE -pthread)
target_include_directories(test_classic_qd_screen PRIVATE ${CLASSIC_TESTS})
target_link_libraries(test_classic_qd_screen PRIVATE classic_mem classic_glue classic_grafport ${CLASSIC_CFM_LIB})
add_test(NAME classic_qd_screen COMMAND test_classic_qd_screen)
set_tests_properties(classic_qd_screen PROPERTIES TIMEOUT 120)
classic_window_test(qd_screen)
# The offsets of classic_qd_native.h against the real QD.h (the 64-bit half: the Mac types are stubbed where the framework headers are not built;
# the 32-bit half is classic_qd_native_check in LaunchCFMApp).
if (CMAKE_SIZEOF_VOID_P EQUAL 8)  # the stub of the Mac types (qd_stub) is for 64-bit hosts
add_executable(test_classic_qd_native ${CMAKE_CURRENT_SOURCE_DIR}/classic_qd_native_check.c)
target_compile_definitions(test_classic_qd_native PRIVATE CLASSIC_QD_CHECK_MAIN)
target_compile_options(test_classic_qd_native PRIVATE -std=c11 -Wall -Wextra)
target_include_directories(test_classic_qd_native PRIVATE ${CLASSIC_TESTS}/qd_stub ${CMAKE_CURRENT_SOURCE_DIR}/../../ApplicationServices/QD/include ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME classic_qd_native COMMAND test_classic_qd_native)
endif ()

# The classic 68k launcher back end (plan task L5, first half).
# The host adapter that prepares a CFM-68K container over a classic image (plan task C3).
# classic_mm.c includes the generated AppearanceLib and NavigationLib imports: their thunk pools and cg_ptr are classic_glue's, and the late-bound wrappers
# find Darling's functions through classic_glue_import, which the program or test that links this library defines
add_library(classic_cfm68k_load STATIC classic_cfm68k_load.c classic_mm.c classic_nav.c)
target_include_directories(classic_cfm68k_load PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CLASSIC_CFM_DIR} ${CLASSIC_GEN_DIR})
target_compile_options(classic_cfm68k_load PRIVATE -std=c11 -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion)
target_link_libraries(classic_cfm68k_load PUBLIC classic_image classic_glue ${CLASSIC_CFM_LIB})
add_dependencies(classic_cfm68k_load classic_gen_tables)

add_library(classic_launch STATIC classic_launch.c classic_carbon_host.c classic_mouse.c classic_screen.c)
target_include_directories(classic_launch PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CLASSIC_CFM_DIR})
target_compile_options(classic_launch PRIVATE -std=c11 -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion)
target_link_libraries(classic_launch PUBLIC classic_mem classic_cfm68k_load ${CLASSIC_CFM_LIB})

add_executable(test_classic_launch ${CLASSIC_TESTS}/check_launch.c)
target_compile_options(test_classic_launch PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_compile_definitions(test_classic_launch PRIVATE CLASSIC_M1_DIR="${CLASSIC_TESTS}/m1")
target_include_directories(test_classic_launch PRIVATE ${CLASSIC_TESTS} ${CLASSIC_ROOT}/tests/ppc-cfm)
target_link_libraries(test_classic_launch PRIVATE ${CLASSIC_CFM_LIB} classic_launch)
target_sources(test_classic_launch PRIVATE ${CLASSIC_TESTS}/glue_import_data.c)  # the real resolver is the program's own (cfm_native_m68k.c)
add_test(NAME classic_launch COMMAND test_classic_launch)
classic_window_test(launch)

# Mixed Mode on the classic image (plan task C6): the RoutineDescriptor parser shared with the PowerPC side and the resolver of a UPP
add_executable(test_classic_mm ${CLASSIC_TESTS}/check_mm.c classic_mm.c classic_nav.c ${CLASSIC_TESTS}/glue_import_data.c)
add_dependencies(test_classic_mm classic_gen_tables)
target_compile_options(test_classic_mm PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_classic_mm PRIVATE ${CLASSIC_TESTS} ${CLASSIC_CFM_DIR} ${CMAKE_CURRENT_SOURCE_DIR} ${CLASSIC_GEN_DIR})
target_link_libraries(test_classic_mm PRIVATE classic_glue ${CLASSIC_CFM_LIB})
add_test(NAME classic_mm COMMAND test_classic_mm)

# The 30 imports of Appearance 1.0.1 against declarations written apart from the generator's input, the ten names of 1.1 absent, and SetControlFontStyle pinned
add_executable(test_classic_appearance101 ${CLASSIC_TESTS}/check_appearance101.c ${CLASSIC_TESTS}/glue_import_data.c)
target_compile_options(test_classic_appearance101 PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
target_include_directories(test_classic_appearance101 PRIVATE ${CLASSIC_TESTS})
target_link_libraries(test_classic_appearance101 PRIVATE classic_cfm68k_load classic_image)
add_test(NAME classic_appearance101 COMMAND test_classic_appearance101)

# The 11 imports of Navigation Services 1.0 against declarations written apart from the generator's input, the unserved names absent, and 'navg' undefined
add_executable(test_classic_navigation10 ${CLASSIC_TESTS}/check_navigation10.c ${CLASSIC_TESTS}/glue_import_data.c)
target_compile_options(test_classic_navigation10 PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
target_include_directories(test_classic_navigation10 PRIVATE ${CLASSIC_TESTS})
target_link_libraries(test_classic_navigation10 PRIVATE classic_cfm68k_load classic_image)
add_test(NAME classic_navigation10 COMMAND test_classic_navigation10)

# The Code Fragment Manager's API for 68k code (plan task C7) over the connection table of LaunchCFMApp, on a fake host and fake memory
add_library(classic_cfm STATIC classic_cfm.c)
target_include_directories(classic_cfm PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CLASSIC_CFM_DIR})
target_compile_options(classic_cfm PRIVATE -std=c11 -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion)
target_link_libraries(classic_cfm PUBLIC classic_glue classic_cfm68k_load ${CLASSIC_CFM_LIB})

add_executable(test_classic_cfm ${CLASSIC_TESTS}/check_cfm.c ${CLASSIC_TESTS}/glue_import_data.c)
add_dependencies(test_classic_cfm classic_gen_tables)
target_compile_options(test_classic_cfm PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_classic_cfm PRIVATE ${CLASSIC_TESTS} ${CLASSIC_GEN_DIR} ${CLASSIC_ROOT}/tests/ppc-cfm)
target_compile_definitions(test_classic_cfm PRIVATE CLASSIC_CFM_DRIFT=1)
target_link_libraries(test_classic_cfm PRIVATE classic_cfm classic_image)
add_test(NAME classic_cfm COMMAND test_classic_cfm)
# a test that hangs must end
set_tests_properties(classic_cfm PROPERTIES TIMEOUT 60)

# The choice of the classic screen (classic_screen.h) on a fake of the host's routines
add_executable(test_classic_screen ${CLASSIC_TESTS}/check_screen.c classic_screen.c)
target_compile_options(test_classic_screen PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_classic_screen PRIVATE ${CLASSIC_TESTS} ${CLASSIC_CFM_DIR})
target_link_libraries(test_classic_screen PRIVATE classic_image)
add_test(NAME classic_screen COMMAND test_classic_screen)

# The low-memory globals of the mouse (classic_mouse.h)
add_executable(test_classic_mouse ${CLASSIC_TESTS}/check_mouse.c classic_mouse.c)
target_compile_options(test_classic_mouse PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_classic_mouse PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CLASSIC_GEN_DIR})
add_dependencies(test_classic_mouse classic_gen_tables)
target_link_libraries(test_classic_mouse PRIVATE classic_image)
add_test(NAME classic_mouse COMMAND test_classic_mouse)

# What the classic screen does when the window system asks to close it (HIToolbox ClassicClose.h)
add_executable(test_classic_close ${CLASSIC_TESTS}/check_close.c)
target_compile_options(test_classic_close PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
add_test(NAME classic_close COMMAND test_classic_close)

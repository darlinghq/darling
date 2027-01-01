# SPDX-License-Identifier: GPL-3.0-only
# Host tests of the PEF container parser, run with ctest. They are built with the build machine's
# compiler and need no Darling build.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	cmake_minimum_required(VERSION 3.16)  # SKIP_RETURN_CODE
endif()
project(pef-tests C)
if(APPLE)
	# check_{upp,call,gate}.c set _POSIX_C_SOURCE before ppc_as.h, hiding mkdtemp in <unistd.h>
	add_compile_definitions(_DARWIN_C_SOURCE)
endif()
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	enable_testing()
endif()

set(PEF_DIR ${CMAKE_CURRENT_SOURCE_DIR}/..)

add_library(pef_host STATIC ${PEF_DIR}/pef.c ${PEF_DIR}/pef_pidata.c ${PEF_DIR}/pef_loader.c ${PEF_DIR}/pef_reloc.c ${PEF_DIR}/pef_prepare.c ${PEF_DIR}/pef_exports.c)
target_include_directories(pef_host PUBLIC ${PEF_DIR}/include)
target_compile_options(pef_host PRIVATE -std=c99 -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion)

add_executable(test_pef_container ${CMAKE_CURRENT_SOURCE_DIR}/pef_container.c)
target_compile_options(test_pef_container PRIVATE -std=c99 -Wall -Wextra -Wpedantic)
target_link_libraries(test_pef_container PRIVATE pef_host)
add_test(NAME pef_container COMMAND test_pef_container)

add_executable(test_pef_macbinary ${CMAKE_CURRENT_SOURCE_DIR}/macbinary.c)
target_compile_options(test_pef_macbinary PRIVATE -std=c99 -Wall -Wextra -Wpedantic)
target_link_libraries(test_pef_macbinary PRIVATE pef_host)
add_test(NAME pef_macbinary COMMAND test_pef_macbinary)

add_executable(test_pef_pidata ${CMAKE_CURRENT_SOURCE_DIR}/pef_pidata.c)
target_compile_options(test_pef_pidata PRIVATE -std=c99 -Wall -Wextra -Wpedantic)
target_link_libraries(test_pef_pidata PRIVATE pef_host)
add_test(NAME pef_pidata COMMAND test_pef_pidata)
# a mutant that loops 2^32 times over empty counts must fail, not just run slowly
set_tests_properties(pef_pidata PROPERTIES TIMEOUT 1)
add_executable(test_pef_loader ${CMAKE_CURRENT_SOURCE_DIR}/pef_loader.c)
target_compile_options(test_pef_loader PRIVATE -std=c99 -Wall -Wextra -Wpedantic)
target_link_libraries(test_pef_loader PRIVATE pef_host)
add_test(NAME pef_loader COMMAND test_pef_loader)
add_executable(test_pef_reloc ${CMAKE_CURRENT_SOURCE_DIR}/pef_reloc.c)
target_compile_options(test_pef_reloc PRIVATE -std=c99 -Wall -Wextra -Wpedantic)
target_link_libraries(test_pef_reloc PRIVATE pef_host)
add_test(NAME pef_reloc COMMAND test_pef_reloc)

add_executable(test_pef_prepare ${CMAKE_CURRENT_SOURCE_DIR}/pef_prepare.c)
target_compile_options(test_pef_prepare PRIVATE -std=c99 -Wall -Wextra -Wpedantic)
target_include_directories(test_pef_prepare PRIVATE ${PEF_DIR})
target_link_libraries(test_pef_prepare PRIVATE pef_host)
add_test(NAME pef_prepare COMMAND test_pef_prepare)

add_executable(test_pef_exports ${CMAKE_CURRENT_SOURCE_DIR}/pef_exports.c)
target_compile_options(test_pef_exports PRIVATE -std=c99 -Wall -Wextra -Wpedantic)
target_link_libraries(test_pef_exports PRIVATE pef_host)
add_test(NAME pef_exports COMMAND test_pef_exports)

add_executable(test_pef_m68k ${CMAKE_CURRENT_SOURCE_DIR}/pef_m68k.c)
target_compile_options(test_pef_m68k PRIVATE -std=c99 -Wall -Wextra -Wpedantic)
target_include_directories(test_pef_m68k PRIVATE ${PEF_DIR})
target_link_libraries(test_pef_m68k PRIVATE pef_host)
add_test(NAME pef_m68k COMMAND test_pef_m68k)

# The hello fixture of LaunchCFMApp (tests/ppc-cfm) through libpef; -std=c11 and the launcher include path are
# for B1b's cfm_initblock.h checks
set(CFM_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../../tests/ppc-cfm)
set(CFM_LAUNCHER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../frameworks/Carbon/LaunchCFMApp)
set(CARBONCORE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../frameworks/CoreServices/src/CarbonCore)
add_executable(test_pef_cfm_fixture ${CFM_DIR}/check_fixture.c)
target_compile_options(test_pef_cfm_fixture PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_pef_cfm_fixture PRIVATE ${CFM_DIR} ${CFM_LAUNCHER_DIR})
target_link_libraries(test_pef_cfm_fixture PRIVATE pef_host)
add_test(NAME pef_cfm_fixture COMMAND test_pef_cfm_fixture)
add_executable(make_pef_cfm_fixture ${CFM_DIR}/make_fixture.c)
target_compile_options(make_pef_cfm_fixture PRIVATE -std=c11 -Wall -Wextra -Wpedantic)

# Checks libpef against real PEF files, one file per run; not built unless asked for, not a ctest
option(PEF_BUILD_PEFCHECK "Build tools/pefcheck, the host tool that runs libpef over real PEF files" OFF)
if(PEF_BUILD_PEFCHECK)
	add_executable(pefcheck ${PEF_DIR}/tools/pefcheck.c)
	target_compile_options(pefcheck PRIVATE -std=c99 -Wall -Wextra -Wpedantic)
	target_link_libraries(pefcheck PRIVATE pef_host)
endif()

# Lists the imports of PEF files (input of tests/ppc-cfm/coverage/coverage.py); small and checked by ctest
add_executable(pefimports ${PEF_DIR}/tools/pefimports.c)
target_compile_options(pefimports PRIVATE -std=c99 -Wall -Wextra -Wpedantic)
target_link_libraries(pefimports PRIVATE pef_host)
find_program(PEF_PYTHON3 python3)
if(PEF_PYTHON3)
	add_test(NAME pefimports_fixture COMMAND ${PEF_PYTHON3} -I ${CMAKE_CURRENT_SOURCE_DIR}/pefimports_test.py
		$<TARGET_FILE:pefimports> $<TARGET_FILE:make_pef_cfm_fixture>)
	# the import-coverage report (tests/ppc-cfm/coverage) on synthetic inputs, and a mutation test of it
	set(COVERAGE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../../tests/ppc-cfm/coverage)
	add_test(NAME coverage_py COMMAND ${PEF_PYTHON3} -I ${COVERAGE_DIR}/test_coverage.py)
	add_test(NAME coverage_mutants COMMAND ${PEF_PYTHON3} -I ${COVERAGE_DIR}/test_mutants.py)
	# a mutant of the reach set that never ends must fail, not wait for the default timeout
	set_tests_properties(coverage_py PROPERTIES TIMEOUT 30)
	# cfm_callbacks.inc is what coverage.py writes from the headers of the tree, libc, libpthread and xnu's sys/signal.h; skipped
	# (77) without those submodules, in which case the checked-in file is not compared with anything
	set(ROOT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../..)
	set(SDK_INCLUDE ${ROOT_DIR}/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include)
	add_test(NAME cfm_callbacks_fresh COMMAND ${PEF_PYTHON3} -I ${COVERAGE_DIR}/check_callbacks_fresh.py
		${ROOT_DIR}/src/frameworks/Carbon/LaunchCFMApp/cfm_callbacks.inc ${ROOT_DIR}/src/frameworks ${ROOT_DIR}/basic-headers
		${ROOT_DIR}/framework-include ${SDK_INCLUDE} ${ROOT_DIR}/src/external/libc/include
		${ROOT_DIR}/src/external/libpthread/include ${ROOT_DIR}/src/external/xnu/bsd/sys/signal.h
		${ROOT_DIR}/src/external/Quesa/SDK/Includes)
	set_tests_properties(cfm_callbacks_fresh PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
	# every _HI routine that classic_toolbox.c asks Carbon for must be in cfm_toolbox_carbon_names, or a PEF program ends at its first call;
	# the second test runs the check on a list without one of the names and must fail
	set(CFM_LAUNCHER_SRC ${ROOT_DIR}/src/frameworks/Carbon/LaunchCFMApp)
	add_test(NAME cfm_carbon_names COMMAND ${PEF_PYTHON3} -I ${CMAKE_CURRENT_SOURCE_DIR}/../../../tests/ppc-cfm/check_carbon_names.py
		${CFM_LAUNCHER_SRC}/cfm_toolbox.c ${ROOT_DIR}/src/frameworks/Carbon/Classic/classic_toolbox.c)
	add_test(NAME cfm_carbon_names_mutant COMMAND ${CMAKE_COMMAND} -DPYTHON=${PEF_PYTHON3} -DCHECK=${CMAKE_CURRENT_SOURCE_DIR}/../../../tests/ppc-cfm/check_carbon_names.py
		-DTOOLBOX=${CFM_LAUNCHER_SRC}/cfm_toolbox.c -DCLASSIC=${ROOT_DIR}/src/frameworks/Carbon/Classic/classic_toolbox.c
		-DWORK=${CMAKE_CURRENT_BINARY_DIR}/carbon_names_mutant -P ${CMAKE_CURRENT_SOURCE_DIR}/carbon_names_mutant.cmake)
	set_tests_properties(coverage_mutants PROPERTIES TIMEOUT 120)
endif()
# The host-testable core of LaunchCFMApp: everything but the PowerPC thunk, on a fake of the host seam.
# cfm_front holds the launcher front end without a classic_launch definition so Classic's tests can link the real
# classic_launch beside it with no stub archive in the link; cfm_core pairs cfm_front with cfm_classic_stub in order.
add_library(cfm_front STATIC ${CFM_LAUNCHER_DIR}/cfm_status.c ${CFM_LAUNCHER_DIR}/cfm_layout.c
	${CFM_LAUNCHER_DIR}/cfm_resolve.c ${CFM_LAUNCHER_DIR}/cfm_fragments.c ${CFM_LAUNCHER_DIR}/cfm_fragments_carbon.c ${CFM_LAUNCHER_DIR}/cfm_libmap.c ${CFM_LAUNCHER_DIR}/cfm_qd.c ${CFM_LAUNCHER_DIR}/cfm_bridge.c ${CFM_LAUNCHER_DIR}/cfm_toolbox.c ${CFM_LAUNCHER_DIR}/cfm_classic_calls.c ${CFM_LAUNCHER_DIR}/cfm_classic_video_none.c ${CFM_LAUNCHER_DIR}/cfm_classic_absent.c ${CFM_LAUNCHER_DIR}/cfm_lm.c ${CFM_LAUNCHER_DIR}/cfm_classic_files_stub.c ${CFM_LAUNCHER_DIR}/../Classic/classic_toolbox.c ${CFM_LAUNCHER_DIR}/../Classic/classic_stdfile.c ${CFM_LAUNCHER_DIR}/cfm_stdclib.c
	${CFM_LAUNCHER_DIR}/cfm_pkg1.c ${CFM_LAUNCHER_DIR}/cfm_pkg2.c ${CFM_LAUNCHER_DIR}/cfm_pkg3.c ${CFM_LAUNCHER_DIR}/cfm_pkg4.c ${CFM_LAUNCHER_DIR}/cfm_pkg5.c ${CFM_LAUNCHER_DIR}/cfm_pkg6.c ${CFM_LAUNCHER_DIR}/cfm_pkg7.c
	${CFM_LAUNCHER_DIR}/cfm_launch.c ${CFM_LAUNCHER_DIR}/cfm_run.c ${CFM_LAUNCHER_DIR}/cfm_upp.c ${CFM_LAUNCHER_DIR}/cfm_callable.c ${CFM_LAUNCHER_DIR}/cfm_codepool.c ${CFM_LAUNCHER_DIR}/cfm_gate.c ${CFM_LAUNCHER_DIR}/cfm_native.c ${CFM_LAUNCHER_DIR}/cfm_gestalt.c ${CFM_LAUNCHER_DIR}/cfm_vectors.c ${CFM_LAUNCHER_DIR}/cfm_adapt.c
	${CFM_LAUNCHER_DIR}/cfm_mixedmode.c ${CFM_LAUNCHER_DIR}/cfm_host_posix.c ${CFM_LAUNCHER_DIR}/cfm_trace.c ${CFM_LAUNCHER_DIR}/cfm_trap_export_stub.c ${CFM_LAUNCHER_DIR}/cfm_records_stub.c ${CFM_LAUNCHER_DIR}/cfm_appheap_stub.c
	${CFM_LAUNCHER_DIR}/cfm_initblock.c ${CFM_LAUNCHER_DIR}/cfm_file.c ${CFM_LAUNCHER_DIR}/cfm_unpack.c ${CFM_LAUNCHER_DIR}/cfm_main.c ${CFM_LAUNCHER_DIR}/cfm_app_files.c
	${CFM_LAUNCHER_DIR}/cfm_resfork.c ${CFM_LAUNCHER_DIR}/cfm_resource.c)
target_include_directories(cfm_front PUBLIC ${CFM_LAUNCHER_DIR} ${CARBONCORE_DIR} ${CFM_LAUNCHER_DIR}/../Classic)
target_compile_options(cfm_front PRIVATE -std=c11 -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion)
# cfm_native.c calls realpath, which glibc's headers do not declare in strict C11
target_compile_definitions(cfm_front PRIVATE _DEFAULT_SOURCE)
# -pthread, not find_package(Threads): these tests are always built for the Linux host, and in Darling's build
# FindThreads keeps its results in the cache that the Mach-O directories share, where its checks fail under the
# Darwin target flags; a build directory where they ran first could then never find threads here.
target_compile_options(cfm_front PUBLIC -pthread)
target_link_options(cfm_front PUBLIC -pthread)
target_link_libraries(cfm_front PUBLIC pef_host ${CMAKE_DL_LIBS} m)
if(APPLE)
	# cfm_toolbox.c and cfm_lm.c refer to the scrap routines of the classic layer as weak symbols (a host test of the bridge has no Classic). Mach-O's
	# static link refuses an undefined symbol, weak or not, unless -U allows it; the symbol is then 0 at run time, as on ELF.
	set(CFM_SCRAP_MAY_BE_UNDEFINED -Wl,-U,_classic_scrap_ZeroScrap -Wl,-U,_classic_scrap_note_put -Wl,-U,_classic_scrap_InfoScrap
		-Wl,-U,_classic_scrap_refresh)
	target_link_options(cfm_front PUBLIC ${CFM_SCRAP_MAY_BE_UNDEFINED})
endif()

# The classic Toolbox state (working directories, zones, trap tables, VBL queue ...) call by call on a fake of Carbon
add_executable(test_classic_tb ${CFM_DIR}/check_classic_tb.c ${CFM_LAUNCHER_DIR}/../Classic/classic_toolbox.c)
target_compile_options(test_classic_tb PRIVATE -std=c11 -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion)
target_include_directories(test_classic_tb PRIVATE ${CFM_LAUNCHER_DIR}/../Classic)
add_test(NAME classic_tb COMMAND test_classic_tb)

add_library(cfm_classic_stub STATIC ${CFM_LAUNCHER_DIR}/cfm_classic_stub.c ${CFM_LAUNCHER_DIR}/cfm_classic_lowmem_stub.c)
target_include_directories(cfm_classic_stub PRIVATE ${CFM_LAUNCHER_DIR} ${CFM_LAUNCHER_DIR}/../Classic)
target_compile_options(cfm_classic_stub PRIVATE -std=c11 -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion)

add_library(cfm_core INTERFACE)
target_link_libraries(cfm_core INTERFACE cfm_front cfm_classic_stub)

add_executable(test_cfm_host_posix ${CFM_DIR}/check_host_posix.c)
target_compile_options(test_cfm_host_posix PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_host_posix PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_host_posix PRIVATE cfm_core)
add_test(NAME cfm_host_posix COMMAND test_cfm_host_posix)
set_tests_properties(cfm_host_posix PROPERTIES SKIP_RETURN_CODE 77)

add_executable(test_cfm_initblock ${CFM_DIR}/check_initblock.c)
target_compile_options(test_cfm_initblock PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_initblock PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_initblock PRIVATE cfm_core)
add_test(NAME cfm_initblock COMMAND test_cfm_initblock)

add_executable(test_cfm_file ${CFM_DIR}/check_file.c)
target_compile_options(test_cfm_file PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_file PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_file PRIVATE cfm_core)
add_test(NAME cfm_file COMMAND test_cfm_file)
set_tests_properties(cfm_file PROPERTIES SKIP_RETURN_CODE 77)

add_executable(test_cfm_resfork ${CFM_DIR}/check_resfork.c)
target_compile_options(test_cfm_resfork PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_resfork PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_resfork PRIVATE cfm_core)
add_test(NAME cfm_resfork COMMAND test_cfm_resfork)

add_executable(test_cfm_resource ${CFM_DIR}/check_resource.c)
target_compile_options(test_cfm_resource PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_resource PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_resource PRIVATE cfm_core)
add_test(NAME cfm_resource COMMAND test_cfm_resource)

# The same launch setup over Darling's own reader of resource files (ResourcesImpl.cpp, built as it is against the stand-in headers
# of tests/ppc-cfm/rm_shim); needs a C++ compiler, and is left out without one
include(CheckLanguage)
check_language(CXX)
if(CMAKE_CXX_COMPILER)
	enable_language(CXX)
	set(RM_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../frameworks/CoreServices/src/CarbonCore)
	add_executable(test_cfm_rm_real ${CFM_DIR}/check_rm_real.cpp ${RM_DIR}/ResourcesImpl.cpp)
	set_target_properties(test_cfm_rm_real PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
	target_compile_options(test_cfm_rm_real PRIVATE -Wall -Wextra -Wno-multichar -Wno-missing-field-initializers)
	target_include_directories(test_cfm_rm_real PRIVATE ${CFM_DIR}/rm_shim ${CFM_DIR} ${RM_DIR})
	target_link_libraries(test_cfm_rm_real PRIVATE cfm_core)
	add_test(NAME cfm_rm_real COMMAND test_cfm_rm_real)
	set_tests_properties(cfm_rm_real PROPERTIES SKIP_RETURN_CODE 77)
endif()

add_executable(test_cfm_main ${CFM_DIR}/check_main.c)
target_compile_options(test_cfm_main PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_main PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_main PRIVATE cfm_core)
add_test(NAME cfm_main COMMAND test_cfm_main)
set_tests_properties(cfm_main PROPERTIES SKIP_RETURN_CODE 77)

add_executable(test_cfm_app_files ${CFM_DIR}/check_app_files.c)
target_compile_options(test_cfm_app_files PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_app_files PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_app_files PRIVATE cfm_core)
add_test(NAME cfm_app_files COMMAND test_cfm_app_files)

add_executable(test_cfm_qd ${CFM_DIR}/check_qd.c)
target_compile_options(test_cfm_qd PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_qd PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_qd PRIVATE cfm_core)
add_test(NAME cfm_qd COMMAND test_cfm_qd)

add_executable(test_cfm_bridge ${CFM_DIR}/check_bridge.c)
target_compile_options(test_cfm_bridge PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_bridge PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_bridge PRIVATE cfm_core)
add_test(NAME cfm_bridge COMMAND test_cfm_bridge)

add_executable(test_cfm_classic_absent ${CFM_DIR}/check_classic_absent.c)
target_compile_options(test_cfm_classic_absent PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
# the result codes are checked against CarbonCore's MacErrors.h, with stand-ins for the two headers it includes
target_include_directories(test_cfm_classic_absent PRIVATE ${CFM_DIR} ${CFM_DIR}/macerrors_shim
	${CMAKE_CURRENT_SOURCE_DIR}/../../frameworks/CoreServices/include)
target_link_libraries(test_cfm_classic_absent PRIVATE cfm_core)
add_test(NAME cfm_classic_absent COMMAND test_cfm_classic_absent)

# The InterfaceLib low-memory accessors that Carbon does not have
add_executable(test_cfm_lm ${CFM_DIR}/check_lm.c ${CFM_LAUNCHER_DIR}/cfm_lm.c)
if(APPLE)
	target_link_options(test_cfm_lm PRIVATE ${CFM_SCRAP_MAY_BE_UNDEFINED})  # it links cfm_lm.c on its own, without cfm_front
endif()
target_compile_options(test_cfm_lm PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_lm PRIVATE ${CFM_LAUNCHER_DIR} ${CFM_LAUNCHER_DIR}/../Classic)
add_test(NAME cfm_lm COMMAND test_cfm_lm)

# the InterfaceLib packages of LaunchCFMApp (cfm_pkgN.c)
foreach(n RANGE 1 7)
	add_executable(test_cfm_pkg${n} ${CFM_DIR}/check_pkg${n}.c)
	target_compile_options(test_cfm_pkg${n} PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
	target_include_directories(test_cfm_pkg${n} PRIVATE ${CFM_DIR})
	target_link_libraries(test_cfm_pkg${n} PRIVATE cfm_core)
	add_test(NAME cfm_pkg${n} COMMAND test_cfm_pkg${n})
endforeach()

# The records and tables whose address the program gets or gives, with the driver of the screens itself (classic_video.c)
add_executable(test_cfm_guest_records ${CFM_DIR}/check_guest_records.c ${CFM_LAUNCHER_DIR}/../Classic/classic_video.c)
target_compile_options(test_cfm_guest_records PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_guest_records PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_guest_records PRIVATE cfm_core)
if(NOT APPLE)
	# at base 0 the bridge's static records are the program's, as in the 32-bit process, if they are below 4 GiB
	target_compile_options(test_cfm_guest_records PRIVATE -fno-pie)
	target_link_options(test_cfm_guest_records PRIVATE -no-pie)
endif()
add_test(NAME cfm_guest_records COMMAND test_cfm_guest_records)

add_executable(test_cfm_toolbox ${CFM_DIR}/check_toolbox.c)
target_compile_options(test_cfm_toolbox PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_toolbox PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_toolbox PRIVATE cfm_core)
add_test(NAME cfm_toolbox COMMAND test_cfm_toolbox)

add_executable(test_cfm_layout ${CFM_DIR}/check_layout.c)
target_compile_options(test_cfm_layout PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_layout PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_layout PRIVATE cfm_core)
add_test(NAME cfm_layout COMMAND test_cfm_layout)

add_executable(test_cfm_libmap ${CFM_DIR}/check_libmap.c)
target_compile_options(test_cfm_libmap PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_libmap PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_libmap PRIVATE cfm_core)
add_test(NAME cfm_libmap COMMAND test_cfm_libmap)

add_executable(test_cfm_resolve ${CFM_DIR}/check_resolve.c)
target_compile_options(test_cfm_resolve PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_resolve PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_resolve PRIVATE cfm_core)
add_test(NAME cfm_resolve COMMAND test_cfm_resolve)

add_executable(test_cfm_fragments ${CFM_DIR}/check_fragments.c)
target_compile_options(test_cfm_fragments PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_fragments PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_fragments PRIVATE cfm_core)
add_test(NAME cfm_fragments COMMAND test_cfm_fragments)

add_executable(test_cfm_memfrag ${CFM_DIR}/check_memfrag.c)
target_compile_options(test_cfm_memfrag PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_memfrag PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_memfrag PRIVATE cfm_core)
# the test runs a second thread where the table's lock is let go (test_release_all_owns, test_close_owns); Mach-O's linker has no --wrap, and the test
# defines the function itself there
if(NOT APPLE)
	target_link_options(test_cfm_memfrag PRIVATE -Wl,--wrap=pthread_mutex_unlock)
endif()
add_test(NAME cfm_memfrag COMMAND test_cfm_memfrag)
add_executable(test_cfm_staticrd ${CFM_DIR}/check_staticrd.c)
target_compile_options(test_cfm_staticrd PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_staticrd PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_staticrd PRIVATE cfm_core)
add_test(NAME cfm_staticrd COMMAND test_cfm_staticrd)

# The registration hook of CarbonCore's ppc slice (GetSharedLibrary and FindSymbol); its dispatch is plain C
add_executable(test_cfm_hook ${CFM_DIR}/check_hook.c ${CARBONCORE_DIR}/CFMLoaderHook.c)
target_compile_options(test_cfm_hook PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_hook PRIVATE ${CARBONCORE_DIR})
add_test(NAME cfm_hook COMMAND test_cfm_hook)

# the same hook driven through LaunchCFMApp's adapter and the connection table
add_executable(test_cfm_carbon ${CFM_DIR}/check_carbon.c ${CARBONCORE_DIR}/CFMLoaderHook.c)
target_compile_options(test_cfm_carbon PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_carbon PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_carbon PRIVATE cfm_core)
add_test(NAME cfm_carbon COMMAND test_cfm_carbon)

add_executable(test_cfm_stdclib ${CFM_DIR}/check_stdclib.c)
target_compile_options(test_cfm_stdclib PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_stdclib PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_stdclib PRIVATE cfm_core)
add_test(NAME cfm_stdclib COMMAND test_cfm_stdclib)
# the words of cfm_stdclib.c are the assembly of cfm_setjmp.s (skipped without llvm-mc)
add_test(NAME cfm_stdclib_asm COMMAND sh ${CFM_DIR}/check_stdclib_asm.sh $<TARGET_FILE:test_cfm_stdclib> ${CFM_LAUNCHER_DIR}/cfm_setjmp.s)
set_tests_properties(cfm_stdclib_asm PROPERTIES SKIP_RETURN_CODE 77)

add_executable(test_cfm_adapt ${CFM_DIR}/check_adapt.c)
target_compile_options(test_cfm_adapt PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_adapt PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_adapt PRIVATE cfm_core)
add_test(NAME cfm_adapt COMMAND test_cfm_adapt)

add_executable(test_cfm_launch ${CFM_DIR}/check_launch.c)
target_compile_options(test_cfm_launch PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_launch PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_launch PRIVATE cfm_core)
add_test(NAME cfm_launch COMMAND test_cfm_launch)

# CFM-68K containers (tests/ppc-cfm/fixture_m68k.h) through cfm_prepare on the posix host: no 68k code runs here
add_executable(test_cfm_m68k_launch ${CFM_DIR}/check_m68k_launch.c)
target_compile_options(test_cfm_m68k_launch PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_m68k_launch PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_m68k_launch PRIVATE cfm_core)
add_test(NAME cfm_m68k_launch COMMAND test_cfm_m68k_launch)
set_tests_properties(cfm_m68k_launch PROPERTIES SKIP_RETURN_CODE 77)

# The thunk words are compared with the bytes of the ppc toolchain's assembler (tools/ppc-toolchain), found through the
# DARLING_PPC_TOOLCHAIN directory in the environment of ctest or else on PATH; without it the test reports SKIP (exit 77)
# after its other checks pass, it does not pass silently.
add_executable(test_cfm_upp ${CFM_DIR}/check_upp.c)
target_compile_options(test_cfm_upp PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_upp PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_upp PRIVATE cfm_core)
add_test(NAME cfm_upp COMMAND test_cfm_upp)
set_tests_properties(cfm_upp PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)

# The words of cfm_call.s, the thunk through which the launcher calls CFM code, against the toolchain's assembler (SKIP, as above, without it)
add_executable(test_cfm_call ${CFM_DIR}/check_call.c)
target_compile_options(test_cfm_call PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_call PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_call PRIVATE cfm_core)
add_test(NAME cfm_call COMMAND test_cfm_call ${CFM_LAUNCHER_DIR}/cfm_call.s)
set_tests_properties(cfm_call PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)

add_executable(test_cfm_codepool ${CFM_DIR}/check_codepool.c)
target_compile_options(test_cfm_codepool PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_codepool PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_codepool PRIVATE cfm_core)
add_test(NAME cfm_codepool COMMAND test_cfm_codepool)

# The words of the gate (cfm_gate.c) against the toolchain's assembler (SKIP without it), and what its entry calls
add_executable(test_cfm_gate ${CFM_DIR}/check_gate.c)
target_compile_options(test_cfm_gate PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_gate PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_gate PRIVATE cfm_core)
add_test(NAME cfm_gate COMMAND test_cfm_gate)
set_tests_properties(cfm_gate PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)

add_executable(test_cfm_native ${CFM_DIR}/check_native.c)
target_compile_options(test_cfm_native PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_native PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_native PRIVATE cfm_core)
add_test(NAME cfm_native COMMAND test_cfm_native)

add_executable(test_cfm_gestalt ${CFM_DIR}/check_gestalt.c)
target_compile_options(test_cfm_gestalt PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_gestalt PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_gestalt PRIVATE cfm_core)
add_test(NAME cfm_gestalt COMMAND test_cfm_gestalt)

add_executable(test_cfm_vectors ${CFM_DIR}/check_vectors.c)
target_compile_options(test_cfm_vectors PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_vectors PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_vectors PRIVATE cfm_core)
add_test(NAME cfm_vectors COMMAND test_cfm_vectors)

add_executable(test_cfm_mixedmode ${CFM_DIR}/check_mixedmode.c)
target_compile_options(test_cfm_mixedmode PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_mixedmode PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_mixedmode PRIVATE cfm_core)
add_test(NAME cfm_mixedmode COMMAND test_cfm_mixedmode)

add_executable(test_cfm_run ${CFM_DIR}/check_run.c)
target_compile_options(test_cfm_run PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
target_include_directories(test_cfm_run PRIVATE ${CFM_DIR})
target_link_libraries(test_cfm_run PRIVATE cfm_core)
add_test(NAME cfm_run COMMAND test_cfm_run)

# The PowerPC run harness: the fixtures of tests/ppc-cfm prepared and started by the core of LaunchCFMApp (cfm_core) on a
# guest that is Dolphin's PowerPC interpreter (tests/ppc-cfm/pefrun.c). Off unless a darling-dolphin-ppc source dir is
# given, so default builds and CI need neither it nor a C++ toolchain. Configure this directory on its own
# (cmake -S src/libpef/tests -DPEF_RUN_DOLPHIN_DIR=<darling-dolphin-ppc>), not together with DARLING_EMU_GUESTS=ppc, which
# builds the same dolphin-ppc target. The backend is mldr's own darling_ppc.cpp. An aarch64 host needs the aarch64
# support of darlinghq/darling-dolphin-ppc#1.
# CI later: a job on ubuntu-24.04 and ubuntu-24.04-arm that installs cmake, ninja-build, g++-14 and libfmt-dev, checks out
# darling-dolphin-ppc beside this repository, then runs
#   cmake -S src/libpef/tests -B build -G Ninja -DCMAKE_CXX_COMPILER=g++-14 -DPEF_RUN_DOLPHIN_DIR=<that checkout>
#   cmake --build build && ctest --test-dir build --output-on-failure --no-tests=error
set(PEF_RUN_DOLPHIN_DIR "" CACHE PATH "darling-dolphin-ppc source tree; enables the PowerPC run tests")
if(PEF_RUN_DOLPHIN_DIR AND NOT TARGET dolphin-ppc)
	enable_language(CXX)
	set(MLDR_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../startup/mldr)
	add_subdirectory(${PEF_RUN_DOLPHIN_DIR} ${CMAKE_CURRENT_BINARY_DIR}/dolphin-ppc EXCLUDE_FROM_ALL)
	add_library(pefrun_backend SHARED ${MLDR_DIR}/emu/ppc/backend/darling_ppc.cpp)
	set_target_properties(pefrun_backend PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON
		CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
	target_link_libraries(pefrun_backend PRIVATE dolphin-ppc)
	target_link_options(pefrun_backend PRIVATE -Wl,--no-undefined)

	# the cfm_host of the harness
	add_library(pefrun STATIC ${CFM_DIR}/pefrun.c)
	target_compile_options(pefrun PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_include_directories(pefrun PUBLIC ${CFM_DIR} ${MLDR_DIR})
	target_link_libraries(pefrun PUBLIC cfm_core pefrun_backend)

	add_executable(test_pef_run ${CFM_DIR}/run_fixture.c)
	target_compile_options(test_pef_run PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(test_pef_run PRIVATE pefrun)
	add_test(NAME pef_run COMMAND test_pef_run)
	set_tests_properties(pef_run PROPERTIES TIMEOUT 60)

	# The launcher's own flow (cfm_main) through the real call thunk, assembled from cfm_call.s by the ppc toolchain's as (SKIP
	# without it). Each mutant replaces one word of the thunk by a nop and passes only if the named check then fails.
	add_executable(test_pef_thunk ${CFM_DIR}/run_thunk.c)
	target_compile_options(test_pef_thunk PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(test_pef_thunk PRIVATE pefrun)
	add_test(NAME pef_thunk COMMAND test_pef_thunk ${CFM_LAUNCHER_DIR}/cfm_call.s)
	set_tests_properties(pef_thunk PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
	function(pef_thunk_mutant mutant scenario expect)
		add_test(NAME pef_thunk_mutant_${mutant} COMMAND test_pef_thunk ${CFM_LAUNCHER_DIR}/cfm_call.s --mutate=${mutant} ${scenario})
		set_tests_properties(pef_thunk_mutant_${mutant} PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77 PASS_REGULAR_EXPRESSION "${expect}")
	endfunction()
	pef_thunk_mutant(thunk-no-lr-save hello "guest did not return")
	pef_thunk_mutant(thunk-no-save-r2 args "FAIL: args: the caller's r2 was saved at 20\\(SP\\)")
	pef_thunk_mutant(thunk-no-r2-load hello "FAIL: hello: output is hello's message")
	pef_thunk_mutant(thunk-no-arg args "FAIL: args: r3 in the callee is the argument")
	pef_thunk_mutant(thunk-no-restore-r2 hello "FAIL: hello: r2 restored by the thunk")

	# The sizes of the harness: the arena, the bridge entries, the vectors and the recorded bridge calls (run_arena.c), each
	# scenario in a process of its own because the arena is mapped once.
	add_executable(test_pef_arena ${CFM_DIR}/run_arena.c)
	target_compile_options(test_pef_arena PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(test_pef_arena PRIVATE pefrun)
	foreach(scenario default small env badenv tiny window)
		add_test(NAME pef_arena_${scenario} COMMAND test_pef_arena ${scenario})
		set_tests_properties(pef_arena_${scenario} PROPERTIES TIMEOUT 60)
	endforeach()

	# The classic-only Toolbox calls (working directories, zones, trap tables, VBL tasks, SysEnvirons ...) from PEF applications made
	# from scripts of calls, on each core of the emulation (interpreter, cached interpreter, JIT) and with the mutants that must be seen
	add_executable(test_pef_classic_tb ${CFM_DIR}/run_classic_tb.c)
	target_compile_options(test_pef_classic_tb PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(test_pef_classic_tb PRIVATE pefrun)
	foreach(core interpreter cached jit)
		add_test(NAME pef_classic_tb_${core} COMMAND test_pef_classic_tb)
		set_tests_properties(pef_classic_tb_${core} PROPERTIES TIMEOUT 120 ENVIRONMENT "DARLING_PPC_CORE=${core}")
		add_test(NAME pef_window_classic_tb_${core} COMMAND test_pef_classic_tb)
		set_tests_properties(pef_window_classic_tb_${core} PROPERTIES TIMEOUT 120 ENVIRONMENT "DARLING_PPC_CORE=${core};PEFRUN_WINDOW=1")
	endforeach()
	function(pef_classic_tb_mutant mutant expect)
		add_test(NAME pef_classic_tb_mutant_${mutant} COMMAND test_pef_classic_tb --mutate=${mutant})
		set_tests_properties(pef_classic_tb_mutant_${mutant} PROPERTIES TIMEOUT 120 PASS_REGULAR_EXPRESSION "${expect}")
		add_test(NAME pef_window_classic_tb_mutant_${mutant} COMMAND test_pef_classic_tb --mutate=${mutant})
		set_tests_properties(pef_window_classic_tb_mutant_${mutant} PROPERTIES TIMEOUT 120 ENVIRONMENT "PEFRUN_WINDOW=1"
			PASS_REGULAR_EXPRESSION "${expect}")
	endfunction()
	pef_classic_tb_mutant(skip-lock "FAIL: classic-tb: LockMemory is noErr")
	pef_classic_tb_mutant(zone-swap "FAIL: classic-tb: SystemZone is the system zone")
	pef_classic_tb_mutant(trap-same "FAIL: classic-tb: the trap manager scenario ran")
	pef_classic_tb_mutant(skip-wd "FAIL: classic-tb: OpenWD gave a working directory")
	# A classic application's first calls (InitGraf and its siblings) resolved to the bridge routines of cfm_bridge.c
	add_executable(test_pef_classic ${CFM_DIR}/run_classic.c)
	target_compile_options(test_pef_classic PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(test_pef_classic PRIVATE pefrun)
	add_test(NAME pef_classic COMMAND test_pef_classic)
	set_tests_properties(pef_classic PROPERTIES TIMEOUT 60)
	add_test(NAME pef_classic_mutant_shift_thePort COMMAND test_pef_classic --mutate=shift-thePort)
	set_tests_properties(pef_classic_mutant_shift_thePort PROPERTIES TIMEOUT 60
		PASS_REGULAR_EXPRESSION "FAIL: classic-init: whose fields are those of Table 2-1")
	add_test(NAME pef_classic_mutant_skip_init_cursor COMMAND test_pef_classic --mutate=skip-init-cursor)
	set_tests_properties(pef_classic_mutant_skip_init_cursor PROPERTIES TIMEOUT 60
		PASS_REGULAR_EXPRESSION "FAIL: classic-init: seven bridge routines")
	add_test(NAME pef_classic_mutant_nil_thePort COMMAND test_pef_classic --mutate=nil-thePort)
	set_tests_properties(pef_classic_mutant_nil_thePort PROPERTIES TIMEOUT 60
		PASS_REGULAR_EXPRESSION "guest did not return: InitGraf: the pointer to thePort")

	# The same fixture through cfm_main, as the PowerPC LaunchCFMApp runs it: the call thunk of cfm_call.s and the gate of
	# cfm_gate.c, whose entry and thunks are guest code and whose dispatch is a function of the test's process (SKIP without the
	# ppc toolchain's assembler). Each mutant replaces one word of the entry or of a thunk by a nop.
	add_test(NAME pef_classic_gate COMMAND test_pef_classic --gate ${CFM_LAUNCHER_DIR}/cfm_call.s)
	set_tests_properties(pef_classic_gate PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
	function(pef_classic_gate_mutant mutant expect)
		add_test(NAME pef_classic_${mutant} COMMAND test_pef_classic --gate ${CFM_LAUNCHER_DIR}/cfm_call.s --mutate=${mutant})
		set_tests_properties(pef_classic_${mutant} PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77 PASS_REGULAR_EXPRESSION "${expect}")
	endfunction()
	pef_classic_gate_mutant(gate-no-r11 "guest did not return: no bridge routine has the number")
	pef_classic_gate_mutant(gate-no-index "guest did not return: no bridge routine has the number")
	pef_classic_gate_mutant(gate-no-store-r3 "guest did not return: InitGraf: the pointer to thePort")
	pef_classic_gate_mutant(gate-no-lr-save "guest did not return: exception")
	pef_classic_gate_mutant(gate-no-pop "guest did not return: exception")
	# the launcher as it was before the gate: a host with no bridge cannot resolve InterfaceLib's Toolbox names
	pef_classic_gate_mutant(gate-no-bridge "imported symbol not found: symbol \"InitGraf\" not found in \"InterfaceLib\"")

	# A classic application's Mixed Mode calls: NewRoutineDescriptor makes a reverse thunk, CallUniversalProc calls it. The
	# refusals (a 68K ISA, a pointer that no descriptor made, procedure information of a register based routine) stop the
	# guest with the routine's message, which the ctest entry matches.
	add_executable(test_pef_mixedmode ${CFM_DIR}/run_mixedmode.c)
	target_compile_options(test_pef_mixedmode PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(test_pef_mixedmode PRIVATE pefrun)
	add_test(NAME pef_mixedmode COMMAND test_pef_mixedmode)
	# the same through the gate: the routines read r3 to r8 from the words of the entry's frame, and CallUniversalProc's nested
	# call runs inside that entry
	add_test(NAME pef_mixedmode_gate COMMAND test_pef_mixedmode --gate)
	set_tests_properties(pef_mixedmode_gate PROPERTIES TIMEOUT 60)
	function(pef_mixedmode_gate_mutant n expect)
		add_test(NAME pef_mixedmode_gate_no_store_r${n} COMMAND test_pef_mixedmode --gate --mutate=gate-no-store-r${n})
		set_tests_properties(pef_mixedmode_gate_no_store_r${n} PROPERTIES TIMEOUT 60 PASS_REGULAR_EXPRESSION "${expect}")
	endfunction()
	# r7 to r10 are not used by the fixture's procedure; the words that store them are pinned by tests/ppc-cfm/check_gate.c
	pef_mixedmode_gate_mutant(3 "guest did not return: CallUniversalProc: the pointer is not a routine descriptor")
	pef_mixedmode_gate_mutant(4 "FAIL: mixedmode: and returned proc's result")
	pef_mixedmode_gate_mutant(5 "guest did not return: NewRoutineDescriptor: this is a 68K routine")
	pef_mixedmode_gate_mutant(6 "FAIL: mixedmode: and returned proc's result")
	add_test(NAME pef_mixedmode_m68k COMMAND test_pef_mixedmode m68k)
	set_tests_properties(pef_mixedmode_m68k PROPERTIES TIMEOUT 60
		PASS_REGULAR_EXPRESSION "guest did not return: NewRoutineDescriptor: this is a 68K routine")
	add_test(NAME pef_mixedmode_mutant_plain_pointer COMMAND test_pef_mixedmode --mutate=plain-pointer)
	set_tests_properties(pef_mixedmode_mutant_plain_pointer PROPERTIES TIMEOUT 60
		PASS_REGULAR_EXPRESSION "guest did not return: CallUniversalProc: the pointer is not a routine descriptor")
	add_test(NAME pef_mixedmode_mutant_register_procinfo COMMAND test_pef_mixedmode --mutate=register-procinfo)
	set_tests_properties(pef_mixedmode_mutant_register_procinfo PROPERTIES TIMEOUT 60
		PASS_REGULAR_EXPRESSION "guest did not return: CallUniversalProc: the procedure information does not describe a stack-based routine")
	set_tests_properties(pef_mixedmode PROPERTIES TIMEOUT 60)

	# A PEF program that sorts with qsort and a comparator of its own: the import is the qsort adapter of cfm_adapt.c, which gives
	# the comparator to libSystem's qsort as a thunk. lfind, which has a procedure pointer and no adapter, is refused when it is
	# resolved; no thunk pool makes the adapter refuse the call.
	add_executable(test_pef_adapt ${CFM_DIR}/run_adapt.c)
	target_compile_options(test_pef_adapt PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(test_pef_adapt PRIVATE pefrun)
	add_test(NAME pef_adapt COMMAND test_pef_adapt sort)
	add_test(NAME pef_adapt_unadapted COMMAND test_pef_adapt unadapted)
	add_test(NAME pef_adapt_mutant_no_pool COMMAND test_pef_adapt --mutate=no-pool)
	add_test(NAME pef_adapt_gate COMMAND test_pef_adapt --gate sort)
	add_test(NAME pef_adapt_gate_mutant_no_pool COMMAND test_pef_adapt --gate --mutate=no-pool)
	set_tests_properties(pef_adapt pef_adapt_unadapted pef_adapt_gate PROPERTIES TIMEOUT 60)
	set_tests_properties(pef_adapt_gate_mutant_no_pool PROPERTIES TIMEOUT 60
		PASS_REGULAR_EXPRESSION "guest did not return: qsort: this environment has no thunk pool")
	set_tests_properties(pef_adapt_mutant_no_pool PROPERTIES TIMEOUT 60
		PASS_REGULAR_EXPRESSION "guest did not return: qsort: this environment has no thunk pool")

	# qd.thePort read after InitGraf and after each call that changes the current port (cfm_bridge_call's refresh)
	add_executable(test_pef_port ${CFM_DIR}/run_port.c)
	target_compile_options(test_pef_port PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(test_pef_port PRIVATE pefrun)
	add_test(NAME pef_port COMMAND test_pef_port)
	set_tests_properties(pef_port PROPERTIES TIMEOUT 60)
	add_test(NAME pef_port_mutant_skip_init_cursor COMMAND test_pef_port --mutate=skip-init-cursor)
	set_tests_properties(pef_port_mutant_skip_init_cursor PROPERTIES TIMEOUT 60
		PASS_REGULAR_EXPRESSION "FAIL: port: and after InitCursor changed the port by itself")
	add_test(NAME pef_port_mutant_no_refresh COMMAND test_pef_port --mutate=no-refresh)
	set_tests_properties(pef_port_mutant_no_refresh PROPERTIES TIMEOUT 60
		PASS_REGULAR_EXPRESSION "FAIL: port: and after SetPort")
	# A classic application's Menu, Window, File, Desk and Standard File manager calls, resolved to the bridge routines of
	# cfm_toolbox.c and run against a fake of Darling's Carbon. Each mutant breaks one thing, and its entry passes only if
	# the named check then fails.
	add_executable(test_pef_toolbox ${CFM_DIR}/run_toolbox.c)
	target_compile_options(test_pef_toolbox PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(test_pef_toolbox PRIVATE pefrun)
	add_test(NAME pef_toolbox COMMAND test_pef_toolbox)
	set_tests_properties(pef_toolbox PROPERTIES TIMEOUT 60)
	add_test(NAME pef_toolbox_mutant_skip_inval COMMAND test_pef_toolbox --mutate=skip-inval)
	set_tests_properties(pef_toolbox_mutant_skip_inval PROPERTIES TIMEOUT 60
		PASS_REGULAR_EXPRESSION "FAIL: toolbox: ten bridge routines were called")
	add_test(NAME pef_toolbox_mutant_shift_rect COMMAND test_pef_toolbox --mutate=shift-rect)
	set_tests_properties(pef_toolbox_mutant_shift_rect PROPERTIES TIMEOUT 60
		PASS_REGULAR_EXPRESSION "FAIL: toolbox: InvalWindowRect got the window of the current port")
	add_test(NAME pef_toolbox_mutant_skip_get_file COMMAND test_pef_toolbox --mutate=skip-get-file)
	set_tests_properties(pef_toolbox_mutant_skip_get_file PROPERTIES TIMEOUT 60
		PASS_REGULAR_EXPRESSION "FAIL: toolbox: the results the application read back")
	add_test(NAME pef_toolbox_mutant_vref_out COMMAND test_pef_toolbox --mutate=vref-out)
	set_tests_properties(pef_toolbox_mutant_vref_out PROPERTIES TIMEOUT 60
		PASS_REGULAR_EXPRESSION "FAIL: toolbox: the results the application read back")
	# The same run through the real call thunk and the gate (SKIP without the ppc toolchain's assembler): PowerPC code reaches the
	# bridge routines of cfm_toolbox.c through a thunk of the gate, against a fake of Carbon (the native environment itself is
	# check_native.c's).
	add_test(NAME pef_toolbox_gate COMMAND test_pef_toolbox --gate ${CFM_LAUNCHER_DIR}/cfm_call.s)
	set_tests_properties(pef_toolbox_gate PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
	add_test(NAME pef_toolbox_gate_mutant_skip_inval COMMAND test_pef_toolbox --gate ${CFM_LAUNCHER_DIR}/cfm_call.s --mutate=skip-inval)
	set_tests_properties(pef_toolbox_gate_mutant_skip_inval PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77
		PASS_REGULAR_EXPRESSION "FAIL: toolbox: ten bridge routines were called")
	add_test(NAME pef_toolbox_gate_mutant_vref_out COMMAND test_pef_toolbox --gate ${CFM_LAUNCHER_DIR}/cfm_call.s --mutate=vref-out)
	set_tests_properties(pef_toolbox_gate_mutant_vref_out PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77
		PASS_REGULAR_EXPRESSION "FAIL: toolbox: the results the application read back")
	# The Scrap Manager, Desk Manager and Delay names of the same kind (run_scrap.c): the data goes through a handle in the
	# application's own memory.
	add_executable(test_pef_scrap ${CFM_DIR}/run_scrap.c)
	target_compile_options(test_pef_scrap PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(test_pef_scrap PRIVATE pefrun)
	add_test(NAME pef_scrap COMMAND test_pef_scrap)
	set_tests_properties(pef_scrap PROPERTIES TIMEOUT 60)
	add_test(NAME pef_scrap_mutant_skip_put COMMAND test_pef_scrap --mutate=skip-put)
	set_tests_properties(pef_scrap_mutant_skip_put PROPERTIES TIMEOUT 60
		PASS_REGULAR_EXPRESSION "FAIL: scrap: six bridge routines were called")
	add_test(NAME pef_scrap_mutant_offset_out COMMAND test_pef_scrap --mutate=offset-out)
	set_tests_properties(pef_scrap_mutant_offset_out PROPERTIES TIMEOUT 60
		PASS_REGULAR_EXPRESSION "FAIL: scrap: the results the application read back")
	add_test(NAME pef_scrap_mutant_skip_delay COMMAND test_pef_scrap --mutate=skip-delay)
	set_tests_properties(pef_scrap_mutant_skip_delay PROPERTIES TIMEOUT 60
		PASS_REGULAR_EXPRESSION "FAIL: scrap: six bridge routines were called")

	# GetSharedLibrary and FindSymbol through CarbonCore's hook, LaunchCFMApp's adapter and its connection table; the
	# transition vectors they return are called on the interpreter. skip-trap makes a vector enter its stub two
	# instructions late, bad-toc gives it a TOC base of 0x1234.
	add_executable(test_pef_fragments ${CFM_DIR}/run_fragments.c ${CARBONCORE_DIR}/CFMLoaderHook.c)
	target_compile_options(test_pef_fragments PRIVATE -std=gnu11 -Wall -Wextra -Wpedantic)
	target_link_libraries(test_pef_fragments PRIVATE pefrun)
	add_test(NAME pef_fragments COMMAND test_pef_fragments)
	set_tests_properties(pef_fragments PROPERTIES TIMEOUT 60)
	add_test(NAME pef_fragments_mutant_skip_trap COMMAND test_pef_fragments --mutate=skip-trap)
	set_tests_properties(pef_fragments_mutant_skip_trap PROPERTIES TIMEOUT 60
		PASS_REGULAR_EXPRESSION "FAIL: fragments: it reached the bridge routine InitCursor once")
	add_test(NAME pef_fragments_mutant_bad_toc COMMAND test_pef_fragments --mutate=bad-toc)
	set_tests_properties(pef_fragments_mutant_bad_toc PROPERTIES TIMEOUT 60
		PASS_REGULAR_EXPRESSION "FAIL: fragments: the vector's TOC word is 0")

	# Mutants: each breaks one thing the run must notice, and passes only if that named check fails.
	# skip-r2-restore turns the fixture's "lwz r2,20(r1)" after the call into a nop; break-reloc points the
	# message relocation at the code section.
	add_test(NAME pef_run_mutant_skip_r2_restore COMMAND test_pef_run --mutate=skip-r2-restore hello)
	set_tests_properties(pef_run_mutant_skip_r2_restore PROPERTIES TIMEOUT 60
		PASS_REGULAR_EXPRESSION "FAIL: hello: r2 restored by the fixture")
	add_test(NAME pef_run_mutant_break_reloc COMMAND test_pef_run --mutate=break-reloc hello)
	set_tests_properties(pef_run_mutant_break_reloc PROPERTIES TIMEOUT 60 PASS_REGULAR_EXPRESSION "FAIL: hello: output")

	# swap-init-main calls main before init
	add_test(NAME pef_run_mutant_swap_init_main COMMAND test_pef_run --mutate=swap-init-main lifecycle)
	set_tests_properties(pef_run_mutant_swap_init_main PROPERTIES TIMEOUT 60
		PASS_REGULAR_EXPRESSION "FAIL: lifecycle: output, init then main")

	# thunk-no-toc makes the reverse thunk skip its load of r2
	add_test(NAME pef_run_mutant_thunk_no_toc COMMAND test_pef_run --mutate=thunk-no-toc thunk)
	set_tests_properties(pef_run_mutant_thunk_no_toc PROPERTIES TIMEOUT 60
		PASS_REGULAR_EXPRESSION "FAIL: thunk: inside the procedure r2 was the vector's TOC base")

	# The scenarios of the StdCLib runtime (setjmp, foreign-range, foreign-key, slots). Each runtime mutant patches one word of
	# the code page that cfm_prepare installed (cfm_setjmp.s) and passes only if its scenario then fails in the way
	# named by the regular expression: a main that returned a nonzero value, a trap, or a guest that did not return.
	function(pef_run_mutant mutant scenario expect)
		add_test(NAME pef_run_mutant_${mutant} COMMAND test_pef_run --mutate=${mutant} ${scenario})
		set_tests_properties(pef_run_mutant_${mutant} PROPERTIES TIMEOUT 60 PASS_REGULAR_EXPRESSION "${expect}")
	endfunction()
	set(returned "main returned 0x[0-9a-f]+.*FAIL: setjmp: exit value 0")
	foreach(mutant setjmp-toc longjmp-toc longjmp-gprs setjmp-overflow)
		pef_run_mutant(${mutant} setjmp "${returned}")
	endforeach()
	# what main returns names the register that went wrong: 0x5e5e5e5e a floating point register, 0x00a5c000 and
	# 0x0005c000 the condition register, 0x3332 r13 and r20 (their values xor the clobbers), 1 the value of longjmp(buf, 0)
	foreach(mutant longjmp-f14 longjmp-f22 longjmp-f30 longjmp-f31)
		pef_run_mutant(${mutant} setjmp "main returned 0x5e5e5e5e")
	endforeach()
	foreach(mutant setjmp-cr longjmp-cr)
		pef_run_mutant(${mutant} setjmp "main returned 0x00a5c000")
	endforeach()
	pef_run_mutant(longjmp-cr2-only setjmp "main returned 0x0005c000")
	pef_run_mutant(longjmp-low-gprs setjmp "main returned 0x00003332")
	pef_run_mutant(longjmp-zero setjmp "main returned 0x00000001")
	pef_run_mutant(longjmp-sp setjmp "guest did not return: exception.*FAIL: setjmp: the guest ran and came back")
	pef_run_mutant(setjmp-no-reuse setjmp "guest did not return: exception 1 .cause 0x20000,")
	pef_run_mutant(longjmp-no-range foreign-range "FAIL: foreign-range: the guest stopped on a trap")
	pef_run_mutant(longjmp-no-key foreign-key "FAIL: foreign-key: the guest stopped on a trap")
	pef_run_mutant(setjmp-cap slots "FAIL: slots: 64 setjmps returned")

	# The harness's programs again with the guest in a window (PEFRUN_WINDOW=1, pefrun.h), as on a host with no free low addresses:
	# code that takes a guest address for a host pointer works in the runs above and crashes in these. The other entries of
	# test_pef_classic_tb are beside its plain ones.
	foreach(program run classic mixedmode adapt port toolbox scrap fragments)
		add_test(NAME pef_window_${program} COMMAND test_pef_${program})
	endforeach()
	add_test(NAME pef_window_mixedmode_gate COMMAND test_pef_mixedmode --gate)
	add_test(NAME pef_window_adapt_gate COMMAND test_pef_adapt --gate sort)
	set_tests_properties(pef_window_run pef_window_classic pef_window_mixedmode pef_window_adapt pef_window_port pef_window_toolbox
		pef_window_scrap pef_window_fragments pef_window_mixedmode_gate pef_window_adapt_gate
		PROPERTIES TIMEOUT 60 ENVIRONMENT "PEFRUN_WINDOW=1")
endif()

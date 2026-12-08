# SPDX-License-Identifier: GPL-3.0-only
# The classic 68k image builder (plan task L2) and its host tests, run with ctest. They are built with the build
# machine's compiler and need no Darling build. The generated tables (trap numbers, low-memory addresses) come from
# tools/classic-gen, which needs Python 3 with PyYAML and the Multiversal submodule (src/external/multiversal). Without the
# submodule a placeholder test reports the skip (exit 77); with it, a missing Python or PyYAML stops the configure.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	cmake_minimum_required(VERSION 3.16)
	project(classic-image C)
	enable_testing()
	set(CLASSIC_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../../../..)
else()
	set(CLASSIC_ROOT ${CMAKE_SOURCE_DIR})
endif()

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

set(CLASSIC_GEN_DIR ${CMAKE_CURRENT_BINARY_DIR}/gen)
set(CLASSIC_GEN_HEADERS ${CLASSIC_GEN_DIR}/classic_traps.h ${CLASSIC_GEN_DIR}/classic_lowmem.h
	${CLASSIC_GEN_DIR}/classic_layouts.h ${CLASSIC_GEN_DIR}/classic_procinfo.h)
file(GLOB CLASSIC_DEFS_FILES ${CLASSIC_DEFS}/*.yaml)
set(CLASSIC_GEN_TOOL ${CLASSIC_ROOT}/tools/classic-gen/gen.py ${CLASSIC_ROOT}/tools/classic-gen/layout.py
	${CLASSIC_ROOT}/tools/classic-gen/glue.py)
add_custom_command(OUTPUT ${CLASSIC_GEN_HEADERS} ${CLASSIC_GEN_DIR}/GUESS.tsv ${CLASSIC_GEN_DIR}/classic_glue_gen.c
	COMMAND ${Python3_EXECUTABLE} -I ${CLASSIC_ROOT}/tools/classic-gen/gen.py --defs ${CLASSIC_DEFS}
		--out ${CLASSIC_GEN_DIR} --mapping ${CMAKE_CURRENT_SOURCE_DIR}/trap-status.tsv
		--glue ${CLASSIC_GEN_DIR}/classic_glue_gen.c
	DEPENDS ${CLASSIC_GEN_TOOL}
		${CMAKE_CURRENT_SOURCE_DIR}/trap-status.tsv ${CLASSIC_DEFS_FILES}
	COMMENT "classic-gen: trap and low-memory tables"
	VERBATIM)

add_library(classic_image STATIC classic_image.c classic_lowmem.c classic_traps.c classic_kind.c classic_world.c ${CLASSIC_GEN_HEADERS})
target_include_directories(classic_image PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} PRIVATE ${CLASSIC_GEN_DIR})
target_compile_options(classic_image PRIVATE -std=c11 -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion)

set(CLASSIC_TESTS ${CLASSIC_ROOT}/tests/m68k-classic)
foreach(check lowmem traps kind world)
	add_executable(test_classic_${check} ${CLASSIC_TESTS}/check_${check}.c)
	target_compile_options(test_classic_${check} PRIVATE -std=c11 -Wall -Wextra -Wpedantic)
	target_include_directories(test_classic_${check} PRIVATE ${CLASSIC_TESTS})
	target_link_libraries(test_classic_${check} PRIVATE classic_image)
	add_test(NAME classic_${check} COMMAND test_classic_${check})
endforeach()

# The generated trap glue (plan task G2): the glue of the traps trap-status.tsv serves with a Darling function. It calls
# those functions by name and leaves them undefined; the tests link mocks, the ppc slice links Carbon.
add_library(classic_glue STATIC classic_glue.c ${CLASSIC_GEN_DIR}/classic_glue_gen.c)
target_include_directories(classic_glue PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(classic_glue PRIVATE -std=c11 -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion)

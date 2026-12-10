# Run with: cmake -P tests/darling-unit.cmake
# Checks cmake/darling_unit.cmake on two small projects: one builds a unit and describes it, the
# other imports it instead of adding its directories and still finds its targets.
get_filename_component(here "${CMAKE_CURRENT_LIST_FILE}" DIRECTORY)
get_filename_component(modules "${here}/../cmake" ABSOLUTE)
set(work "${CMAKE_CURRENT_BINARY_DIR}/darling-unit-test")
if (NOT DEFINED ENV{KEEP_UNIT_TEST})
	file(REMOVE_RECURSE "${work}")
endif()
file(MAKE_DIRECTORY "${work}/src/lib/include" "${work}/src/tool" "${work}/src/extra")

file(WRITE "${work}/src/lib/CMakeLists.txt" "
add_library(stat STATIC lib.c)
add_library(shared SHARED lib.c)
target_link_libraries(shared PUBLIC stat)
add_library(objs OBJECT lib.c)
add_library(iface INTERFACE)
target_include_directories(iface INTERFACE \${CMAKE_CURRENT_SOURCE_DIR}/include)
add_executable(prog lib.c main.c)
add_custom_target(generated)
")
# a directory that is added twice, the first time outside the unit, as src/libsimple is
file(MAKE_DIRECTORY "${work}/src/twice")
file(WRITE "${work}/src/twice/CMakeLists.txt" "
if (NOT DEFINED twice_added)
	set(twice_added TRUE PARENT_SCOPE)
	add_library(first_copy STATIC ../lib/lib.c)
else ()
	add_library(second_copy STATIC ../lib/lib.c)
endif ()
")
file(WRITE "${work}/src/lib/lib.c" "int lib(void) { return 0; }\n")
file(WRITE "${work}/src/lib/main.c" "int main(void) { return 0; }\n")
file(WRITE "${work}/src/tool/CMakeLists.txt" "
add_executable(tool tool.c)
target_link_libraries(tool shared stat iface)
add_dependencies(tool generated)
")
file(WRITE "${work}/src/tool/tool.c" "int main(void) { return 0; }\n")
file(WRITE "${work}/src/extra/CMakeLists.txt" "add_library(extra_lib STATIC ../lib/lib.c)\n")
file(WRITE "${work}/src/CMakeLists.txt" "
cmake_minimum_required(VERSION 3.19)
project(unit_test C)
set(CMAKE_MODULE_PATH \"${modules}\")
include(darling_unit)
add_subdirectory(twice \"\${CMAKE_CURRENT_BINARY_DIR}/twice-first\")
set_property(GLOBAL PROPERTY published_by_the_unit \"value one\")
darling_add_unit(base lib)
darling_add_unit(base twice \"\${CMAKE_CURRENT_BINARY_DIR}/twice-second\")
darling_add_unit(extra extra)
add_subdirectory(tool)
foreach (u IN LISTS DARLING_EXPORT_UNITS)
	darling_export_unit(\${u} GLOBAL_PROPERTIES published_by_the_unit)
endforeach ()
")

function(configure name)
	execute_process(COMMAND ${CMAKE_COMMAND} -S "${work}/src" -B "${work}/${name}" -G "Unix Makefiles" ${ARGN}
		RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)
	if (NOT result EQUAL 0)
		message(SEND_ERROR "configuring ${name} failed:\n${output}\n${error}")
	endif()
endfunction()

# the default build adds the directories; nothing is exported or imported
configure(plain)
if (EXISTS "${work}/plain/units")
	message(SEND_ERROR "a build without DARLING_EXPORT_UNITS must not describe units")
endif()

# a build that describes the unit
configure(producer -DDARLING_EXPORT_UNITS=base -DDARLING_ARCHS=x86_64)
foreach (f base.cmake base.targets)
	if (NOT EXISTS "${work}/producer/units/${f}")
		message(SEND_ERROR "units/${f} was not written")
	endif()
endforeach()
file(READ "${work}/producer/units/base.cmake" described)
foreach (expected "add_library(shared SHARED IMPORTED GLOBAL)" "add_library(stat STATIC IMPORTED GLOBAL)"
		"add_library(objs OBJECT IMPORTED GLOBAL)" "add_library(iface INTERFACE IMPORTED GLOBAL)"
		"add_executable(prog IMPORTED GLOBAL)" "add_custom_target(generated)")
	string(FIND "${described}" "${expected}" at)
	if (at EQUAL -1)
		message(SEND_ERROR "units/base.cmake lacks '${expected}'")
	endif()
endforeach()
string(FIND "${described}" "add_library(second_copy STATIC IMPORTED GLOBAL)" at)
if (at EQUAL -1)
	message(SEND_ERROR "units/base.cmake lacks the second copy of a directory added twice")
endif()
string(FIND "${described}" "set_property(GLOBAL PROPERTY published_by_the_unit [==[value one]==])" at)
if (at EQUAL -1)
	message(SEND_ERROR "units/base.cmake lacks the global property of the unit")
endif()
string(FIND "${described}" "INTERFACE_LINK_LIBRARIES" at)
if (at EQUAL -1)
	message(SEND_ERROR "units/base.cmake lacks the link interface of a shared library")
endif()
string(FIND "${described}" "first_copy" at)
if (NOT at EQUAL -1)
	message(SEND_ERROR "units/base.cmake describes the first copy of a directory added twice")
endif()
string(FIND "${described}" "add_executable(tool " at)
if (NOT at EQUAL -1)
	message(SEND_ERROR "units/base.cmake describes a target outside the unit")
endif()
file(READ "${work}/producer/units/base.targets" ninja_targets)
if (NOT ninja_targets MATCHES "^lib/all\ntwice-second/all")
	message(SEND_ERROR "units/base.targets: '${ninja_targets}', expected lib/all and twice-second/all")
endif()

function(help_has name target out)
	execute_process(COMMAND ${CMAKE_COMMAND} --build "${work}/${name}" --target help
		OUTPUT_VARIABLE help RESULT_VARIABLE result)
	if (help MATCHES "\\.\\.\\. ${target}\n")
		set(${out} TRUE PARENT_SCOPE)
	else()
		set(${out} FALSE PARENT_SCOPE)
	endif()
endfunction()
help_has(producer shared built)
if (NOT built)
	message(SEND_ERROR "the producer does not build the target shared")
endif()

# imported in a build directory other than the one the unit was built in: refused
execute_process(COMMAND ${CMAKE_COMMAND} -S "${work}/src" -B "${work}/elsewhere" -G "Unix Makefiles"
	-DDARLING_PREBUILT_UNITS=base -DDARLING_UNITS_DIR=${work}/producer/units
	RESULT_VARIABLE result ERROR_VARIABLE error OUTPUT_QUIET)
if (result EQUAL 0 OR NOT error MATCHES "was built in")
	message(SEND_ERROR "importing a unit built in another directory must fail (exit ${result}): ${error}")
endif()

# imported with other slices than the unit was built for: refused
execute_process(COMMAND ${CMAKE_COMMAND} -S "${work}/src" -B "${work}/producer"
	-DDARLING_PREBUILT_UNITS=base -DDARLING_EXPORT_UNITS= -DDARLING_ARCHS=i386
	RESULT_VARIABLE result ERROR_VARIABLE error OUTPUT_QUIET)
if (result EQUAL 0 OR NOT error MATCHES "was built with DARLING_ARCHS=x86_64, not i386")
	message(SEND_ERROR "importing a unit built for other slices must fail (exit ${result}): ${error}")
endif()

# imported in the same build directory: the unit's targets exist but are not built, the others are
configure(producer -DDARLING_PREBUILT_UNITS=base -DDARLING_EXPORT_UNITS= -DDARLING_ARCHS=x86_64)
help_has(producer shared built)
if (built)
	message(SEND_ERROR "an imported unit must not be built")
endif()
help_has(producer tool built)
if (NOT built)
	message(SEND_ERROR "a target outside the unit is still built")
endif()
help_has(producer extra_lib built)
if (NOT built)
	message(SEND_ERROR "an unskipped leaf unit is still built")
endif()

# skipped unit: its directory is not added and needs no description, while other targets still build
configure(producer -DDARLING_PREBUILT_UNITS=base -DDARLING_SKIP_UNITS=extra -DDARLING_EXPORT_UNITS= -DDARLING_ARCHS=x86_64)
help_has(producer extra_lib built)
if (built)
	message(SEND_ERROR "a skipped unit must not be built")
endif()
help_has(producer tool built)
if (NOT built)
	message(SEND_ERROR "a non-skipped target must still be built when another unit is skipped")
endif()

# a unit without a description is an error, not a silent build of nothing
execute_process(COMMAND ${CMAKE_COMMAND} -S "${work}/src" -B "${work}/missing" -G "Unix Makefiles"
	-DDARLING_PREBUILT_UNITS=base -DDARLING_UNITS_DIR=${work}/nowhere
	RESULT_VARIABLE result ERROR_VARIABLE error OUTPUT_QUIET)
# CMake wraps the message to its line width, so a line may break between any of the words
if (result EQUAL 0 OR NOT error MATCHES "does[ \t\r\n]+not[ \t\r\n]+exist")
	message(SEND_ERROR "a missing unit description must fail (exit ${result}): ${error}")
endif()
if (NOT DEFINED ENV{KEEP_UNIT_TEST})
	file(REMOVE_RECURSE "${work}")
endif()

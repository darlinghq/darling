# Run with: cmake -P tests/skipped-install.cmake
# install() leaves out a target skipped for lack of a slice (DARLING_NO_SLICE) and its
# $<TARGET_FILE:>, and passes everything else on unchanged: the install step of a project with such a
# target succeeds and installs the rest.
get_filename_component(here "${CMAKE_CURRENT_LIST_FILE}" DIRECTORY)
get_filename_component(source_dir "${here}/.." ABSOLUTE)
set(work "${CMAKE_CURRENT_BINARY_DIR}/skipped-install-work")
file(REMOVE_RECURSE "${work}")

execute_process(
	COMMAND ${CMAKE_COMMAND} -S "${here}/skipped-install" -B "${work}/build" "-DDARLING_SOURCE_DIR=${source_dir}"
	RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)
if (NOT result EQUAL 0)
	message(FATAL_ERROR "configure failed (${result}): ${output} ${error}")
endif ()

execute_process(
	COMMAND ${CMAKE_COMMAND} --install "${work}/build" --prefix "${work}/prefix"
	RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)
if (NOT result EQUAL 0)
	message(FATAL_ERROR "install failed (${result}): ${output} ${error}")
endif ()
if (NOT output MATCHES "code;with;semicolons")
	message(FATAL_ERROR "install(CODE) did not reach the install step in one piece: ${output}")
endif ()
foreach (kept IN ITEMS share/kept.txt share/other.txt)
	if (NOT EXISTS "${work}/prefix/${kept}")
		message(FATAL_ERROR "${kept} was not installed")
	endif ()
endforeach ()
foreach (left_out IN ITEMS bin sbin)
	if (EXISTS "${work}/prefix/${left_out}")
		message(FATAL_ERROR "${left_out} was installed from a skipped target")
	endif ()
endforeach ()
file(REMOVE_RECURSE "${work}")

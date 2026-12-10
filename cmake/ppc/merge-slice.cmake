# Copyright (C) 2026 Lubos Dolezel
#
# cmake -DLIPO=<lipo> -DFAT=<file> -DPPC=<thin ppc file> -P merge-slice.cmake
#
# Makes FAT hold PPC as its ppc slice, next to the slices it already has: an older ppc slice is
# dropped first, so that running the step again is harmless.

cmake_minimum_required(VERSION 3.13)

foreach (var LIPO FAT PPC)
	if (NOT ${var})
		message(FATAL_ERROR "merge-slice: ${var} is not set")
	endif ()
endforeach ()

execute_process(COMMAND "${LIPO}" -archs "${FAT}"
	OUTPUT_VARIABLE archs OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE rc ERROR_VARIABLE err)
if (rc)
	message(FATAL_ERROR "merge-slice: ${LIPO} -archs ${FAT} failed: ${err}")
endif ()
separate_arguments(archs)

set(work "${FAT}.ppc-merge.tmp")
if ("ppc" IN_LIST archs)
	list(LENGTH archs count)
	if (count EQUAL 1)
		# Only the ppc slice is left: nothing to keep.
		file(REMOVE "${work}")
		execute_process(COMMAND "${CMAKE_COMMAND}" -E copy "${PPC}" "${work}" RESULT_VARIABLE rc)
	else ()
		execute_process(COMMAND "${LIPO}" "${FAT}" -remove ppc -output "${work}.thin" RESULT_VARIABLE rc ERROR_VARIABLE err)
		if (rc)
			message(FATAL_ERROR "merge-slice: removing the old ppc slice failed: ${err}")
		endif ()
		execute_process(COMMAND "${LIPO}" -create "${work}.thin" "${PPC}" -output "${work}" RESULT_VARIABLE rc ERROR_VARIABLE err)
		file(REMOVE "${work}.thin")
	endif ()
else ()
	execute_process(COMMAND "${LIPO}" -create "${FAT}" "${PPC}" -output "${work}" RESULT_VARIABLE rc ERROR_VARIABLE err)
endif ()
if (rc)
	file(REMOVE "${work}")
	message(FATAL_ERROR "merge-slice: lipo failed: ${err}")
endif ()
file(RENAME "${work}" "${FAT}")

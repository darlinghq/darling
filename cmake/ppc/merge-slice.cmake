# Copyright (C) 2026 Lubos Dolezel
#
# cmake -DLIPO=<lipo> -DFAT=<file> -DPPC=<thin ppc file> -P merge-slice.cmake
#
# Makes FAT hold PPC as its ppc slice, next to the slices it already has: an older ppc slice is
# dropped first, so that running the step again is harmless. A FAT that already holds exactly PPC is
# not written at all: the link of FAT ends with this step, and the merge step of its own runs after it
# (cmake/darling_ppc.cmake).
#
# The result keeps the modification time of FAT as it was linked. The images that link FAT may be
# linked before this step runs (they need only its other slices); a newer FAT would make ninja link
# them again in the next build, and their own merges would do the same to what links them. When FAT
# already had a ppc slice, only that slice changed, and the time moves one second on, so that
# `cmake --install`, which compares times to the second, copies the file again.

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
	set(present "${FAT}")
	if (NOT count EQUAL 1)
		set(present "${work}.present")
		execute_process(COMMAND "${LIPO}" "${FAT}" -thin ppc -output "${present}" RESULT_VARIABLE rc ERROR_VARIABLE err)
		if (rc)
			message(FATAL_ERROR "merge-slice: reading the ppc slice failed: ${err}")
		endif ()
	endif ()
	execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files "${present}" "${PPC}"
		RESULT_VARIABLE differs OUTPUT_QUIET ERROR_QUIET)
	if (NOT count EQUAL 1)
		file(REMOVE "${present}")
	endif ()
	if (differs EQUAL 0)
		return()
	endif ()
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
if ("ppc" IN_LIST archs)
	set(delay 1000000000)
else ()
	set(delay 0)
endif ()
execute_process(COMMAND python3 -c
	"import os,sys; s=os.stat(sys.argv[1]); os.utime(sys.argv[2], ns=(s.st_atime_ns, s.st_mtime_ns + int(sys.argv[3])))"
	"${FAT}" "${work}" ${delay} RESULT_VARIABLE rc ERROR_VARIABLE err)
if (rc)
	file(REMOVE "${work}")
	message(FATAL_ERROR "merge-slice: setting the time of ${work} failed: ${err}")
endif ()
file(RENAME "${work}" "${FAT}")

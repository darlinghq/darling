# darling_write_if_different(<file> <content>)
#
# file(WRITE) for files that cmake generates while it configures. The file is written only when it does not
# exist yet or its content differs, so running cmake again leaves its timestamp alone: ninja rebuilds whatever
# depends on a file that is newer than its outputs, even when the new file is identical to the old one.
include_guard(GLOBAL)

function(darling_write_if_different file content)
	if (EXISTS "${file}")
		file(READ "${file}" current)
		if (current STREQUAL content)
			return()
		endif ()
	endif ()
	file(WRITE "${file}" "${content}")
endfunction()

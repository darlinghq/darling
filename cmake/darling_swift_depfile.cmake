# Copyright (C) 2026 Lubos Dolezel
#
# Turns the dependency files that swiftc writes into the one depfile of a Swift compile command.
#
#   cmake -DDEPFILE=<out> -DTARGET=<first output of the command> -DINPUTS_FILE=<list>
#         -DIGNORE_DIR=<module cache> -P darling_swift_depfile.cmake
#
# The list names one dependency file per line. swiftc writes one "<outputs> : <inputs>" line per output, in the batch
# mode to one file per source. The inputs are everything it read: Swift modules and interfaces, and the headers and
# module maps of the Clang modules, including the SDK's (-track-system-dependencies). Ninja wants a single rule for
# the first output of the command.
#
# Left out: what is in the module cache (swiftc's own products, which it makes again from the files listed) and files
# that do not exist, which would make ninja run the command every time.

cmake_policy(SET CMP0057 NEW) # IN_LIST
file(READ "${INPUTS_FILE}" inputs)
string(REPLACE "\n" ";" inputs "${inputs}")

set(deps)
set(seen)
foreach(file IN LISTS inputs)
	file(READ "${file}" content)
	string(REPLACE "\n" ";" lines "${content}")
	foreach(line IN LISTS lines)
		string(FIND "${line}" " : " colon)
		if (colon LESS 0)
			continue()
		endif()
		math(EXPR colon "${colon} + 3")
		string(SUBSTRING "${line}" ${colon} -1 line)
		# The files of a batch build list the same inputs, hundreds of thousands of bytes each: split each
		# different list only once.
		string(MD5 hash "${line}")
		if (hash IN_LIST seen)
			continue()
		endif()
		list(APPEND seen ${hash})
		# A space in a path is written as "\ ".
		string(ASCII 1 space)
		string(REPLACE "\\ " "${space}" line "${line}")
		string(REPLACE " " ";" line "${line}")
		string(REPLACE "${space}" " " line "${line}")
		list(APPEND deps ${line})
	endforeach()
endforeach()
list(REMOVE_DUPLICATES deps)

set(rule "")
foreach(dep IN LISTS deps)
	string(FIND "${dep}" "${IGNORE_DIR}/" in_cache)
	if (dep STREQUAL "" OR in_cache EQUAL 0 OR NOT EXISTS "${dep}")
		continue()
	endif()
	string(REPLACE " " "\\ " dep "${dep}")
	string(APPEND rule " \\\n ${dep}")
endforeach()

string(REPLACE " " "\\ " target "${TARGET}")
file(WRITE "${DEPFILE}" "${target}:${rule}\n")
# In a module with many sources they take hundreds of megabytes, and nothing else reads them.
file(REMOVE ${inputs})

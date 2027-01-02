# cmake -DDARLING_SOURCE=<source tree> -DWORK=<scratch directory> -P ppc-aggregate.cmake
#
# Configures tests/ppc-aggregate (cmake/darling_ppc.cmake over stand-in targets) and checks that ppc-slices and
# ppc-slices-merged have the dependencies they are for, that the compiles wait for the generated headers, and that a
# build missing what they need fails to configure instead of building a part of the slice.

cmake_minimum_required(VERSION 3.19)

if (NOT WORK OR NOT DARLING_SOURCE)
	message(FATAL_ERROR "ppc-aggregate: -DDARLING_SOURCE and -DWORK are required")
endif ()
set(fake "${WORK}/toolchain/bin/powerpc-apple-darwin8-gcc")
file(REMOVE_RECURSE "${WORK}")
file(WRITE "${fake}" "#!/bin/sh
case \"$1\" in
-print-file-name=include) echo /nonexistent/include ;;
-print-libgcc-file-name) echo /nonexistent/libgcc.a ;;
esac
")
file(CHMOD "${fake}" PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)

function(configure name)
	execute_process(
		COMMAND "${CMAKE_COMMAND}" -S "${DARLING_SOURCE}/tests/ppc-aggregate" -B "${WORK}/${name}"
			"-DDARLING_SOURCE=${DARLING_SOURCE}" "-DDARLING_PPC_TOOLCHAIN=${WORK}/toolchain" ${ARGN}
		RESULT_VARIABLE rc OUTPUT_VARIABLE output ERROR_VARIABLE error)
	set(rc "${rc}" PARENT_SCOPE)
	set(log "${output}\n${error}" PARENT_SCOPE)
endfunction()

function(expect_failure name pattern)
	configure(${name} ${ARGN})
	if (rc EQUAL 0)
		message(FATAL_ERROR "ppc-aggregate: ${name} configured, but should fail with '${pattern}'")
	endif ()
	if (NOT log MATCHES "${pattern}")
		message(FATAL_ERROR "ppc-aggregate: ${name} failed, but not with '${pattern}':\n${log}")
	endif ()
endfunction()

expect_failure(no-linker "powerpc-apple-darwin8-ld[ \n]+does[ \n]+not[ \n]+exist")
file(WRITE "${WORK}/toolchain/bin/powerpc-apple-darwin8-ld" "")

configure(complete)
if (NOT rc EQUAL 0)
	message(FATAL_ERROR "ppc-aggregate: the complete project does not configure:\n${log}")
endif ()
# the target lists, which the log of a CI build shows
foreach (line IN ITEMS "ppc-slices: 5 targets:" "ppc-slices-merged: 1 targets: core_ppc_merge")
	string(FIND "${log}" "${line}" at)
	if (at EQUAL -1)
		message(FATAL_ERROR "ppc-aggregate: the configure log has no '${line}':\n${log}")
	endif ()
endforeach ()

# the manifest of tests/ppc-slice.cmake: the fat file, the ppc file, the install name
file(READ "${WORK}/complete/ppc-slices.manifest" manifest)
set(expected "${WORK}/complete/libcore.dylib|${WORK}/complete/ppc/libcore.dylib|/usr/lib/libcore.dylib\n")
if (NOT manifest STREQUAL expected)
	message(FATAL_ERROR "ppc-aggregate: the manifest is '${manifest}', not '${expected}'")
endif ()

expect_failure(no-generator "syslog_generate_mig_headers, which generates headers" -DOMIT_GENERATOR=syslog_generate_mig_headers)
# a build that takes the core unit from another job has no generators, or no ppc library, and the Linux part alone has
# no aggregate targets
foreach (case IN ITEMS "skipped-core|-DDARLING_SKIP_UNITS=core|-DOMIT_GENERATOR=ALL" "linux-part|-DDARLING_BUILD_MACHO=OFF|"
		"skipped-all|-DDARLING_SKIP_UNITS=core|-DNO_LIBRARIES=ON")
	string(REPLACE "|" ";" case "${case}")
	list(GET case 0 name)
	list(SUBLIST case 1 -1 options)
	configure(${name} ${options})
	if (NOT rc EQUAL 0)
		message(FATAL_ERROR "ppc-aggregate: ${name} does not configure:\n${log}")
	endif ()
endforeach ()
expect_failure(no-merge "defines no ppc slice to merge" -DNO_MERGE=ON)
expect_failure(no-library "defines no ppc slice to merge" -DNO_LIBRARIES=ON)

message(STATUS "ppc-aggregate: ok")

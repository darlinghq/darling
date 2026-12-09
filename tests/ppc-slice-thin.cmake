# cmake -DDARLING_SOURCE=<source tree> -DTOOLCHAIN_BIN=<dir with the powerpc-apple-darwin8-* tools> -DTRIPLE=<their prefix>
#       -DWORK=<scratch directory> -P ppc-slice-thin.cmake
#
# Runs tests/ppc-slice.cmake in THIN mode over a tree of files written by tests/ppc-slice-thin/fixture.py: every
# library the test reads, as a thin ppc dylib that has the symbols, install name and load commands the test looks for,
# and the manifest that names them. Then breaks the tree in the ways the test is for and checks that it says so.
#
# What the files have is taken from tests/ppc-slice.cmake itself: every path under src/ in it is a library, every
# symbol name in it is defined by every library, except the names the test requires to be absent or private. The test
# fails, and says which name, when it gets a new check of an absent name: add the name to `absent` below.
#
# Prints "ppc-slice-thin: skipped" when the toolchain has no lipo and nm, which read the files.

cmake_minimum_required(VERSION 3.19)

if (NOT WORK OR NOT DARLING_SOURCE OR NOT TOOLCHAIN_BIN OR NOT TRIPLE)
	message(FATAL_ERROR "ppc-slice-thin: -DDARLING_SOURCE, -DTOOLCHAIN_BIN, -DTRIPLE and -DWORK are required")
endif ()

foreach (tool IN ITEMS lipo nm)
	if (NOT EXISTS "${TOOLCHAIN_BIN}/${TRIPLE}-${tool}")
		message(STATUS "ppc-slice-thin: skipped, ${TOOLCHAIN_BIN}/${TRIPLE}-${tool} does not exist")
		return()
	endif ()
endforeach ()
find_program(python3 python3)
if (NOT python3)
	message(STATUS "ppc-slice-thin: skipped, no python3")
	return()
endif ()

set(fixture "${DARLING_SOURCE}/tests/ppc-slice-thin/fixture.py")
set(script "${DARLING_SOURCE}/tests/ppc-slice.cmake")
set(build "${WORK}/build")
file(REMOVE_RECURSE "${WORK}")

# the toolchain's lipo and nm, and an otool of the fixture's
file(MAKE_DIRECTORY "${WORK}/bin")
foreach (tool IN ITEMS lipo nm)
	file(CREATE_LINK "${TOOLCHAIN_BIN}/${TRIPLE}-${tool}" "${WORK}/bin/${TRIPLE}-${tool}" SYMBOLIC)
endforeach ()
file(WRITE "${WORK}/bin/${TRIPLE}-otool" "#!/bin/sh\nexec '${python3}' -I '${fixture}' otool \"$@\"\n")
file(CHMOD "${WORK}/bin/${TRIPLE}-otool" PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)

# the names the test requires to be absent, and the ones it requires to be private
set(absent _CGLTexImageIOSurface2D _CGLReadbackIOSurface _CGLGetShareGroup _CGLSetFullScreenOnDisplay
	_CTFontManagerRegisterFontURLs _CTFontManagerRegisterFontDescriptors _CTLineEnumerateCaretOffsets _CTFontShapeGlyphs
	_CTLineDecorationApplyWithBlock ___emutls_get_address)
set(private __darling_bsd_syscall __darling_machdep_syscall __darling_mach_syscall _linux_syscall _mach_driver_init)

file(READ "${script}" text)
string(REGEX MATCHALL "[ \t|]_[A-Za-z_][A-Za-z0-9_$]*" tokens "${text}")
list(TRANSFORM tokens REPLACE "^[ \t|]" "")
# _sincos is in a pattern for the disassembly, which the pattern above does not see
list(APPEND tokens _sincos)
set(symbols "")
foreach (name IN LISTS tokens)
	if (NOT name IN_LIST absent AND NOT name IN_LIST private)
		string(APPEND symbols "ext ${name}\n")
	endif ()
endforeach ()
foreach (name IN LISTS private)
	string(APPEND symbols "priv ${name}\n")
endforeach ()
file(WRITE "${WORK}/symbols.txt" "${symbols}")
# OpenGL's slice has the gl functions of Mac OS X 10.5
file(STRINGS "${DARLING_SOURCE}/src/frameworks/OpenGL/gen/gl-exports-10.5.txt" gl REGEX "^gl")
list(TRANSFORM gl PREPEND "ext _")
list(JOIN gl "\n" gl_lines)
file(WRITE "${WORK}/symbols-opengl.txt" "${symbols}${gl_lines}\n")

# the files the test reads without the manifest (src/external/<name>)
set(direct libstdcxx/ppc/libgcc_s.1.dylib libstdcxx/ppc/libstdc++.6.dylib libcxx/ppc/libc++.1.dylib
	libcxxabi/ppc/libc++abi.dylib icu/darling/ppc/libicucore.A.dylib)
# the libraries the test reads through the manifest: the paths in it
string(REGEX MATCHALL "src/[A-Za-z0-9_./+-]+" paths "${text}")
list(FILTER paths EXCLUDE REGEX "(\\.txt|\\.cmake|/)$|/ppc/")
list(REMOVE_DUPLICATES paths)

set(system_loads "")
foreach (name IN ITEMS libsystem_kernel libsystem_platform libcompiler_rt libmacho libkeymgr libsystem_c libsystem_m
		libsystem_malloc libsystem_pthread libunwind liblaunch libsystem_notify libsystem_asl libsystem_dnssd)
	list(APPEND system_loads "/usr/lib/system/${name}.dylib")
endforeach ()

# make_library(<file> <arch> <install name> <symbols file> <load>...)
function(make_library file arch install_name symbols_file)
	get_filename_component(directory "${file}" DIRECTORY)
	file(MAKE_DIRECTORY "${directory}")
	execute_process(COMMAND "${python3}" -I "${fixture}" dylib "${file}" ${arch} "${install_name}" ${ARGN}
		INPUT_FILE "${symbols_file}" RESULT_VARIABLE rc ERROR_VARIABLE error)
	if (NOT rc EQUAL 0)
		message(FATAL_ERROR "ppc-slice-thin: fixture.py failed for ${file}: ${error}")
	endif ()
endfunction()

# the files of a library as the test finds them: where the ppc file is, its install name, what it loads
function(library_files path out_file out_id out_loads out_symbols)
	get_filename_component(name "${path}" NAME)
	set(loads "")
	if (name STREQUAL "libSystem.B.dylib")
		set(loads ${system_loads})
	elseif (name STREQUAL "libicucore.A.dylib")
		set(loads /usr/lib/libc++.1.dylib)
	endif ()
	set(symbols "${WORK}/symbols.txt")
	if (name STREQUAL "OpenGL")
		set(symbols "${WORK}/symbols-opengl.txt")
	endif ()
	set(${out_file} "${WORK}/ppc/${path}" PARENT_SCOPE)
	set(${out_id} "/usr/lib/${name}" PARENT_SCOPE)
	set(${out_loads} "${loads}" PARENT_SCOPE)
	set(${out_symbols} "${symbols}" PARENT_SCOPE)
endfunction()

set(manifest "")
foreach (path IN LISTS paths)
	library_files(${path} file id loads symbols_file)
	make_library("${file}" ppc "${id}" "${symbols_file}" ${loads})
	string(APPEND manifest "${build}/${path}|${file}|${id}\n")
endforeach ()
file(WRITE "${WORK}/ppc-slices.manifest" "${manifest}")
foreach (path IN LISTS direct)
	set(loads "")
	if (path MATCHES "libgcc_s")
		set(loads /usr/lib/darling/libdarling_gcc_s.1.dylib)
	elseif (path MATCHES "libstdc|libc\\+\\+\\.")
		set(loads /usr/lib/libc++abi.dylib)
	endif ()
	make_library("${build}/src/external/${path}" ppc /usr/lib/direct.dylib "${WORK}/symbols.txt" ${loads})
endforeach ()

set(launch_exe "${build}/src/frameworks/Carbon/LaunchCFMApp/ppc/LaunchCFMApp")
function(make_launch_exe mode)
	get_filename_component(directory "${launch_exe}" DIRECTORY)
	file(MAKE_DIRECTORY "${directory}")
	execute_process(COMMAND "${python3}" -I "${fixture}" exe "${launch_exe}" "${mode}"
		RESULT_VARIABLE rc ERROR_VARIABLE error)
	if (NOT rc EQUAL 0)
		message(FATAL_ERROR "ppc-slice-thin: fixture.py exe failed for ${launch_exe}: ${error}")
	endif ()
endfunction()
make_launch_exe(pie)

function(run_test out)
	execute_process(
		COMMAND "${CMAKE_COMMAND}" "-DTOOLCHAIN_BIN=${WORK}/bin" "-DTRIPLE=${TRIPLE}" "-DBUILD_DIR=${build}" -DTHIN=ON
			"-DMANIFEST=${WORK}/ppc-slices.manifest" -P "${script}"
		RESULT_VARIABLE rc OUTPUT_VARIABLE output ERROR_VARIABLE error)
	set(rc "${rc}" PARENT_SCOPE)
	# CMake wraps the lines of an error message
	string(REGEX REPLACE "[ \n]+" " " log "${output} ${error}")
	set(${out} "${log}" PARENT_SCOPE)
endfunction()

function(expect_pass)
	run_test(log)
	if (NOT rc EQUAL 0 OR NOT log MATCHES "ppc-slice: ok \\(thin\\)")
		message(FATAL_ERROR "ppc-slice-thin: the thin test fails on a good tree:\n${log}")
	endif ()
endfunction()

function(expect_failure case pattern)
	run_test(log)
	if (rc EQUAL 0)
		message(FATAL_ERROR "ppc-slice-thin: ${case}: the thin test passes")
	endif ()
	if (NOT log MATCHES "${pattern}")
		message(FATAL_ERROR "ppc-slice-thin: ${case}: it fails, but without '${pattern}':\n${log}")
	endif ()
endfunction()

expect_pass()

# a symbol of the contract that a library does not define, and one that a library must not define
library_files(src/external/libc/libsystem_c.dylib file id loads symbols_file)
file(READ "${symbols_file}" all_symbols)
string(REPLACE "ext _printf\n" "" fewer_symbols "${all_symbols}")
if (fewer_symbols STREQUAL all_symbols)
	message(FATAL_ERROR "ppc-slice-thin: ext _printf is not among the symbols of the fixture")
endif ()
file(WRITE "${WORK}/symbols-fewer.txt" "${fewer_symbols}")
make_library("${file}" ppc "${id}" "${WORK}/symbols-fewer.txt" ${loads})
expect_failure("a missing symbol" "libsystem_c.dylib \\(ppc\\) does not define _printf")
make_library("${file}" ppc "${id}" "${symbols_file}" ${loads})
library_files(src/external/cocotron/CoreText/CoreText file id loads symbols_file)
file(WRITE "${WORK}/symbols-more.txt" "${all_symbols}ext _CTLineDecorationApplyWithBlock\n")
make_library("${file}" ppc "${id}" "${WORK}/symbols-more.txt" ${loads})
expect_failure("a symbol that must be absent" "CoreText \\(ppc\\) defines _CTLineDecorationApplyWithBlock")
make_library("${file}" ppc "${id}" "${symbols_file}" ${loads})
expect_pass()

set(victim src/external/libsystem/libSystem.B.dylib)
library_files(${victim} victim_file victim_id victim_loads victim_symbols)

# a ppc file with another install name than the one it was linked for
make_library("${victim_file}" ppc /usr/lib/other.dylib "${victim_symbols}" ${victim_loads})
expect_failure("wrong install name" "libSystem.B.dylib: the install name of the ppc slice is /usr/lib/other.dylib, that of the other slices /usr/lib/libSystem.B.dylib")
# no ppc slice
make_library("${victim_file}" i386 "${victim_id}" "${victim_symbols}")
expect_failure("no ppc slice" "libSystem.B.dylib: .* has the slices 'i386', not ppc alone")
# the ppc slice with another next to it, which only the fat build has
make_library("${victim_file}.i386" i386 "${victim_id}" "${victim_symbols}")
make_library("${victim_file}.ppc" ppc "${victim_id}" "${victim_symbols}" ${victim_loads})
execute_process(COMMAND "${WORK}/bin/${TRIPLE}-lipo" "${victim_file}.ppc" "${victim_file}.i386" -create -output "${victim_file}"
	RESULT_VARIABLE rc ERROR_VARIABLE error)
if (NOT rc EQUAL 0)
	message(FATAL_ERROR "ppc-slice-thin: lipo -create failed: ${error}")
endif ()
expect_failure("a slice next to ppc" "has the slices 'ppc i386', not ppc alone")
# a file that is not there
file(REMOVE "${victim_file}")
expect_failure("missing file" "libSystem.B.dylib was not built")
# a library that is not in the manifest
make_library("${victim_file}" ppc "${victim_id}" "${victim_symbols}" ${victim_loads})
file(READ "${WORK}/ppc-slices.manifest" manifest_text)
string(REPLACE "${build}/${victim}|" "${build}/other|" broken_manifest "${manifest_text}")
file(WRITE "${WORK}/ppc-slices.manifest" "${broken_manifest}")
expect_failure("not in the manifest" "${victim} is not in ")
# a manifest that is not there
file(REMOVE "${WORK}/ppc-slices.manifest")
expect_failure("no manifest" "ppc-slices.manifest does not exist")
# the manifest of a library has no install name
string(REPLACE "|${victim_id}\n" "|\n" no_id_manifest "${manifest_text}")
file(WRITE "${WORK}/ppc-slices.manifest" "${no_id_manifest}")
expect_failure("no install name in the manifest" "has no install name for it")

# a line twice, and a line that is none
file(WRITE "${WORK}/ppc-slices.manifest" "${manifest_text}${build}/${victim}|${victim_file}|${victim_id}\n")
expect_failure("a library twice in the manifest" "${victim} is twice in ")
file(WRITE "${WORK}/ppc-slices.manifest" "${manifest_text}not a line\n")
expect_failure("a malformed manifest" "malformed line in .*: not a line")
file(WRITE "${WORK}/ppc-slices.manifest" "${manifest_text}")

# non-PIE, truncated and missing LaunchCFMApp executables
make_launch_exe(nopie)
expect_failure("non-PIE LaunchCFMApp" "LaunchCFMApp \\(ppc\\) is not PIE")
make_launch_exe(trunc)
expect_failure("truncated LaunchCFMApp" "LaunchCFMApp \\(ppc\\) header is truncated")
file(REMOVE "${launch_exe}")
expect_failure("missing LaunchCFMApp" "LaunchCFMApp \\(ppc\\) was not built")
make_launch_exe(pie)

message(STATUS "ppc-slice-thin: ok")

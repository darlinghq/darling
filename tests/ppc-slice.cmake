# Copyright (C) 2026 Lubos Dolezel
#
# cmake -DTOOLCHAIN_BIN=<dir with the powerpc-apple-darwin8-* tools> -DTRIPLE=<their prefix>
#       -DBUILD_DIR=<build directory> -DMERGE_SCRIPT=<cmake/ppc/merge-slice.cmake> -P ppc-slice.cmake
#
# Checks the ppc slice of a build configured with DARLING_PPC=ON: that the whitelisted libraries are
# fat files with a ppc slice next to the slices clang builds, that libSystem's ppc slice re-exports
# the libraries that have one, that the system call stubs are the entries the contract names, and that
# adding the slice again (the merge step is rerun whenever either side is rebuilt) changes nothing.

set(lipo "${TOOLCHAIN_BIN}/${TRIPLE}-lipo")
set(otool "${TOOLCHAIN_BIN}/${TRIPLE}-otool")
set(nm "${TOOLCHAIN_BIN}/${TRIPLE}-nm")

function(fail message)
	message(FATAL_ERROR "ppc-slice: ${message}")
endfunction()

function(run out)
	execute_process(COMMAND ${ARGN} OUTPUT_VARIABLE output ERROR_VARIABLE error RESULT_VARIABLE rc)
	if (NOT rc EQUAL 0)
		fail("${ARGN} failed: ${error}")
	endif ()
	set(${out} "${output}" PARENT_SCOPE)
endfunction()

set(libraries
	src/external/libsystem/libSystem.B.dylib
	src/external/xnu/darling/src/libsystem_kernel/libsystem_kernel.dylib
	src/external/libplatform/libsystem_platform.dylib
	src/external/compiler-rt/lib/builtins/libcompiler_rt.dylib
	src/external/cctools/libmacho/libmacho.dylib
	src/external/keymgr/libkeymgr.dylib
	src/external/libc/libsystem_c.dylib
	src/libm/libsystem_m.dylib
	src/external/libmalloc/libsystem_malloc.dylib
	src/external/libunwind/libunwind.dylib
	src/external/objc4/runtime/libobjc.A.dylib
	src/external/libpthread/src/libsystem_pthread.dylib
	src/external/icu/darling/libicucore.A.dylib
	src/external/dyld/libdyld.dylib
	src/external/Libinfo/libsystem_info.dylib
	src/external/corefoundation/CoreFoundation
	src/external/foundation/Foundation)

# 1. Every whitelisted library is fat, with the ppc slice
foreach (library IN LISTS libraries)
	set(file "${BUILD_DIR}/${library}")
	if (NOT EXISTS "${file}")
		fail("${file} was not built")
	endif ()
	run(archs "${lipo}" -archs "${file}")
	string(STRIP "${archs}" archs)
	separate_arguments(archs)
	if (NOT "ppc" IN_LIST archs)
		fail("${library} has no ppc slice (${archs})")
	endif ()
	list(REMOVE_ITEM archs ppc)
	if (NOT archs)
		fail("${library} has only the ppc slice: the slices clang builds are gone")
	endif ()
endforeach ()

# 2. libSystem's ppc slice is a ppc dylib that re-exports the libraries that have a ppc build
set(libsystem "${BUILD_DIR}/src/external/libsystem/libSystem.B.dylib")
run(loads "${otool}" -L -arch ppc "${libsystem}")
foreach (reexported IN ITEMS libsystem_kernel libsystem_platform libcompiler_rt libmacho libkeymgr libsystem_c libsystem_m libsystem_malloc libsystem_pthread libunwind)
	if (NOT loads MATCHES "/usr/lib/system/${reexported}.dylib")
		fail("libSystem (ppc) does not load ${reexported}")
	endif ()
endforeach ()
if (NOT loads MATCHES "/usr/lib/libSystem.B.dylib")
	fail("libSystem (ppc) has the wrong install name")
endif ()

# 3. The system call stubs: the BSD stubs call the one entry that fails with ENOSYS
set(kernel "${BUILD_DIR}/src/external/xnu/darling/src/libsystem_kernel/libsystem_kernel.dylib")
run(symbols "${nm}" -m -arch ppc "${kernel}")
foreach (symbol IN ITEMS _access _read _write __darling_bsd_syscall __darling_machdep_syscall __darling_mach_syscall __linux_syscall)
	if (NOT symbols MATCHES "external ${symbol}\n")
		fail("libsystem_kernel (ppc) does not define ${symbol}")
	endif ()
endforeach ()

# 4. libplatform's ppc slice has the OSAtomic functions, the setjmp family, and the locks
set(platform "${BUILD_DIR}/src/external/libplatform/libsystem_platform.dylib")
run(symbols "${nm}" -m -arch ppc "${platform}")
foreach (symbol IN ITEMS _OSAtomicAdd32 _OSAtomicCompareAndSwap32Barrier _OSAtomicTestAndSet _OSAtomicEnqueue _setjmp _longjmp _sigsetjmp _os_unfair_lock_lock)
	if (NOT symbols MATCHES "external ${symbol}\n")
		fail("libsystem_platform (ppc) does not define ${symbol}")
	endif ()
endforeach ()

# 5. The libraries brought up for ppc define the entry points of their contract (a few well known ones each)
set(contract
	"src/external/libc/libsystem_c.dylib|_printf _fclose _qsort _strtol _snprintf _arc4random _getenv _atexit"
	"src/libm/libsystem_m.dylib|_sin _cos _pow _fabs _sqrt _ceil _floor"
	"src/external/libmalloc/libsystem_malloc.dylib|_malloc _free _calloc _realloc _malloc_zone_malloc"
	"src/external/libpthread/src/libsystem_pthread.dylib|_pthread_self _pthread_create _pthread_mutex_lock _pthread_getspecific _pthread_once"
	"src/external/icu/darling/libicucore.A.dylib|_u_strlen _ucnv_open _uloc_getDefault _ucal_open _udat_open"
	"src/external/libunwind/libunwind.dylib|__Unwind_RaiseException __Unwind_Resume _unw_init_local"
	"src/external/objc4/runtime/libobjc.A.dylib|_objc_msgSend _objc_getClass _sel_registerName _class_getName _objc_exception_throw")
foreach (entry IN LISTS contract)
	string(REPLACE "|" ";" entry "${entry}")
	list(GET entry 0 library)
	list(GET entry 1 names)
	separate_arguments(names)
	run(symbols "${nm}" -m -arch ppc "${BUILD_DIR}/${library}")
	foreach (symbol IN LISTS names)
		if (NOT symbols MATCHES "external ${symbol}\n")
			fail("${library} (ppc) does not define ${symbol}")
		endif ()
	endforeach ()
endforeach ()

# 6. Adding the slice again leaves the file as it was
set(scratch "${BUILD_DIR}/ppc-slice-test")
file(REMOVE_RECURSE "${scratch}")
file(MAKE_DIRECTORY "${scratch}")
file(COPY "${libsystem}" DESTINATION "${scratch}")
run(thin "${lipo}" "${scratch}/libSystem.B.dylib" -thin ppc -output "${scratch}/thin-ppc")
run(before "${lipo}" -archs "${scratch}/libSystem.B.dylib")
foreach (round RANGE 1 2)
	execute_process(COMMAND "${CMAKE_COMMAND}" -DLIPO=${lipo} "-DFAT=${scratch}/libSystem.B.dylib" "-DPPC=${scratch}/thin-ppc"
		-P "${MERGE_SCRIPT}" RESULT_VARIABLE rc ERROR_VARIABLE error)
	if (NOT rc EQUAL 0)
		fail("merge-slice failed in round ${round}: ${error}")
	endif ()
endforeach ()
run(after "${lipo}" -archs "${scratch}/libSystem.B.dylib")
if (NOT before STREQUAL after)
	fail("merge-slice changed the slices: ${before} -> ${after}")
endif ()
file(REMOVE_RECURSE "${scratch}")

message(STATUS "ppc-slice: ok")

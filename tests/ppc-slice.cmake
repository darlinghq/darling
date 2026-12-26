# Copyright (C) 2026 Lubos Dolezel
#
# cmake -DTOOLCHAIN_BIN=<dir with the powerpc-apple-darwin8-* tools> -DTRIPLE=<their prefix>
#       -DBUILD_DIR=<build directory> -DMERGE_SCRIPT=<cmake/ppc/merge-slice.cmake> -P ppc-slice.cmake
#
# Checks the ppc slice of a build configured with DARLING_PPC=ON: that the whitelisted libraries are
# fat files with a ppc slice next to the slices clang builds, that libSystem's ppc slice re-exports
# the libraries that have one, that the system call stubs are the entries the contract names, and that
# adding the slice again (the merge step is rerun whenever either side is rebuilt) changes nothing.
#
# With -DTHIN=ON -DMANIFEST=<build directory>/ppc-slices.manifest it checks a build of the target ppc-slices instead,
# which has the thin ppc files and not the fat ones: cmake/darling_ppc.cmake writes the manifest, a line
# "<fat file>|<ppc file>|<install name>" for each slice, and every check that reads a library reads its ppc file.
# Left out: that the slice is next to the clang slices, and that adding it again changes nothing. The install name is
# checked against the name the ppc link was given; that it is the name of the other slices is the fat mode's check.

cmake_minimum_required(VERSION 3.13)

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

# In THIN mode: the fat files of the manifest, and the ppc file and install name of each
set(manifest_fat "")
set(manifest_ppc "")
set(manifest_id "")
if (THIN)
	if (NOT EXISTS "${MANIFEST}")
		fail("${MANIFEST} does not exist")
	endif ()
	file(STRINGS "${MANIFEST}" manifest_lines)
	foreach (line IN LISTS manifest_lines)
		if (NOT line MATCHES "^([^|]+)\\|([^|]+)\\|([^|]*)$")
			fail("malformed line in ${MANIFEST}: ${line}")
		endif ()
		if (CMAKE_MATCH_1 IN_LIST manifest_fat)
			fail("${CMAKE_MATCH_1} is twice in ${MANIFEST}")
		endif ()
		list(APPEND manifest_fat "${CMAKE_MATCH_1}")
		list(APPEND manifest_ppc "${CMAKE_MATCH_2}")
		# prefixed: a list does not keep an empty element
		list(APPEND manifest_id "id:${CMAKE_MATCH_3}")
	endforeach ()
endif ()

# slice_file(<out> <library>): the file the ppc slice of a library (a path in the build directory) is read from
function(slice_file out library)
	if (NOT THIN)
		set(${out} "${BUILD_DIR}/${library}" PARENT_SCOPE)
		return()
	endif ()
	list(FIND manifest_fat "${BUILD_DIR}/${library}" index)
	if (index EQUAL -1)
		fail("${library} is not in ${MANIFEST}")
	endif ()
	list(GET manifest_ppc ${index} ppc_file)
	set(${out} "${ppc_file}" PARENT_SCOPE)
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
	src/external/libcxxabi/libc++abi.dylib
	src/external/libcxx/libc++.1.dylib
	src/libgcc/libgcc_s.1.dylib
	src/external/objc4/runtime/libobjc.A.dylib
	src/external/libpthread/src/libsystem_pthread.dylib
	src/external/icu/darling/libicucore.A.dylib
	src/external/dyld/libdyld.dylib
	src/external/Libinfo/libsystem_info.dylib
	src/launchd/liblaunch/liblaunch.dylib
	src/external/libnotify/libsystem_notify.dylib
	src/external/syslog/libsystem_asl.tproj/libsystem_asl.dylib
	src/external/mDNSResponder/libsystem_dnssd.dylib
	src/native/libFreeType.dylib
	src/native/libcairo.dylib
	src/native/libX11.dylib
	src/external/corefoundation/CoreFoundation
	src/external/foundation/Foundation
	src/external/cfnetwork/src/CFNetwork
	src/frameworks/ColorSync/ColorSync
	src/external/cocotron/Onyx2D/Onyx2D
	src/external/IOKitUser/IOKit
	src/external/cocotron/CoreGraphics/CoreGraphics
	src/external/cocotron/CoreGraphics/X11.backend/X11
	src/frameworks/OpenGL/OpenGL
	src/frameworks/OpenGL/Libraries/libGL.dylib
	src/external/cocotron/CoreText/CoreText
	src/frameworks/ImageIO/ImageIO
	src/frameworks/CoreServices/src/CarbonCore/CarbonCore
	src/frameworks/CoreServices/src/AE/AE
	src/external/sqlite/libsqlite3.0.dylib
	src/external/fmdb/FMDB
	src/frameworks/CoreServices/src/LaunchServices/LaunchServices
	src/frameworks/ApplicationServices/QD/QD
	src/frameworks/ApplicationServices/HIServices/HIServices
	src/external/security/OSX/Security
	src/external/configd/SystemConfiguration.fproj/SystemConfiguration
	src/frameworks/Accelerate/Accelerate
	src/frameworks/Accelerate/vImage/vImage
	src/frameworks/Accelerate/vecLib/vecLib
	src/frameworks/Accelerate/vecLib/vMisc/libvMisc.dylib
	src/frameworks/Accelerate/vecLib/vDSP/libvDSP.dylib
	src/frameworks/Accelerate/vecLib/BLAS/libBLAS.dylib
	src/frameworks/Accelerate/vecLib/LAPACK/libLAPACK.dylib)

# 1. Every whitelisted library is fat, with the ppc slice
foreach (library IN LISTS libraries)
	slice_file(file ${library})
	if (NOT EXISTS "${file}")
		fail("${file} was not built")
	endif ()
	run(archs "${lipo}" -archs "${file}")
	string(STRIP "${archs}" archs)
	if (THIN)
		if (NOT archs STREQUAL "ppc")
			fail("${library}: ${file} has the slices '${archs}', not ppc alone")
		endif ()
		continue()
	endif ()
	separate_arguments(archs)
	if (NOT "ppc" IN_LIST archs)
		fail("${library} has no ppc slice (${archs})")
	endif ()
	list(REMOVE_ITEM archs ppc)
	if (NOT archs)
		fail("${library} has only the ppc slice: the slices clang builds are gone")
	endif ()
endforeach ()

# 1b. The ppc slice has the install name of the other slices: the name that the libraries and programs linked with it
# record, and so the name dyld looks for
foreach (library IN LISTS libraries)
	slice_file(file ${library})
	# otool prints the file name, then the install name
	run(ppc_id "${otool}" -D -arch ppc "${file}")
	string(REGEX MATCH "\n([^\n]+)" ppc_id "${ppc_id}")
	set(ppc_id "${CMAKE_MATCH_1}")
	if (THIN)
		# there is no i386 slice to compare with: this is the name the ppc link was given, which shows the linker
		# applied it, and the fat mode shows it is the name of the other slices
		list(FIND manifest_fat "${BUILD_DIR}/${library}" index)
		list(GET manifest_id ${index} i386_id)
		string(REGEX REPLACE "^id:" "" i386_id "${i386_id}")
		if (i386_id STREQUAL "")
			fail("${library}: ${MANIFEST} has no install name for it")
		endif ()
	else ()
		run(i386_id "${otool}" -D -arch i386 "${file}")
		string(REGEX MATCH "\n([^\n]+)" i386_id "${i386_id}")
		set(i386_id "${CMAKE_MATCH_1}")
	endif ()
	if (ppc_id STREQUAL "" OR NOT ppc_id STREQUAL i386_id)
		fail("${library}: the install name of the ppc slice is ${ppc_id}, that of the other slices ${i386_id}")
	endif ()
endforeach ()

# 2. libSystem's ppc slice is a ppc dylib that re-exports the libraries that have a ppc build
slice_file(libsystem src/external/libsystem/libSystem.B.dylib)
run(loads "${otool}" -L -arch ppc "${libsystem}")
foreach (reexported IN ITEMS libsystem_kernel libsystem_platform libcompiler_rt libmacho libkeymgr libsystem_c libsystem_m libsystem_malloc libsystem_pthread libunwind liblaunch libsystem_notify libsystem_asl libsystem_dnssd)
	if (NOT loads MATCHES "/usr/lib/system/${reexported}.dylib")
		fail("libSystem (ppc) does not load ${reexported}")
	endif ()
endforeach ()
if (NOT loads MATCHES "/usr/lib/libSystem.B.dylib")
	fail("libSystem (ppc) has the wrong install name")
endif ()

# 3. The system call stubs, and the emulation layer they call into (its entries are private, as in the other slices)
slice_file(kernel src/external/xnu/darling/src/libsystem_kernel/libsystem_kernel.dylib)
run(symbols "${nm}" -m -arch ppc "${kernel}")
foreach (symbol IN ITEMS _access _read _write ___linux_syscall)
	if (NOT symbols MATCHES "external ${symbol}\n")
		fail("libsystem_kernel (ppc) does not define ${symbol}")
	endif ()
endforeach ()
foreach (symbol IN ITEMS __darling_bsd_syscall __darling_machdep_syscall __darling_mach_syscall _linux_syscall _mach_driver_init)
	if (NOT symbols MATCHES "non-external \\(was a private external\\) ${symbol}\n")
		fail("libsystem_kernel (ppc) does not define the private ${symbol}")
	endif ()
endforeach ()

# 4. libplatform's ppc slice has the OSAtomic functions, the setjmp family, and the locks
slice_file(platform src/external/libplatform/libsystem_platform.dylib)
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
	"src/external/libnotify/libsystem_notify.dylib|_notify_post _notify_check _notify_cancel _notify_register_check _notify_register_plain _notify_get_state _notify_monitor_file"
	"src/external/syslog/libsystem_asl.tproj/libsystem_asl.dylib|_asl_open _asl_new _asl_set _asl_get _asl_send _asl_match _asl_next _asl_release _asl_append _asl_set_query _syslog _vsyslog"
	"src/launchd/liblaunch/liblaunch.dylib|_bootstrap_parent _bootstrap_look_up _bootstrap_check_in _bootstrap_register _launch_msg _launch_data_alloc __spawn_via_launchd"
	"src/external/Libinfo/libsystem_info.dylib|_mbr_uid_to_uuid _mbr_gid_to_uuid _mbr_uuid_to_id _mbr_check_membership"
	"src/external/mDNSResponder/libsystem_dnssd.dylib|_DNSServiceProcessResult _DNSServiceQueryRecord _DNSServiceRefDeallocate _DNSServiceRefSockFD"
	"src/native/libFreeType.dylib|_FT_Init_FreeType _FT_New_Face _FT_Load_Glyph"
	"src/native/libpng.dylib|_png_create_read_struct _png_read_image"
	"src/native/libcairo.dylib|_cairo_create _cairo_destroy"
	"src/external/libunwind/libunwind.dylib|__Unwind_RaiseException __Unwind_Resume _unw_init_local"
	"src/external/objc4/runtime/libobjc.A.dylib|_objc_msgSend _objc_getClass _sel_registerName _class_getName _objc_exception_throw"
	"src/external/cocotron/CoreText/CoreText|_CTFontCreateWithName _CTFontGetAscent _CTLineCreateWithAttributedString _CTLineDraw _CTFramesetterCreateWithAttributedString _CTFramesetterCreateFrame _CTFrameDraw _CTFontCollectionCreateMatchingFontDescriptorsSortedWithCallback _CTFontManagerIsSupportedFont"
	"src/frameworks/ImageIO/ImageIO|_CGImageSourceCreateWithData _CGImageSourceCreateImageAtIndex _CGImageSourceCopyPropertiesAtIndex _CGImageDestinationCreateWithData _CGImageDestinationAddImage _CGImageDestinationFinalize"
	"src/external/sqlite/libsqlite3.0.dylib|_sqlite3_open_v2 _sqlite3_prepare_v2 _sqlite3_step _sqlite3_finalize _sqlite3_close"
	"src/frameworks/CoreServices/src/LaunchServices/LaunchServices|_LSOpenCFURLRef _LSOpenFromURLSpec _LSFindApplicationForInfo _LSGetApplicationForURL _LSRegisterURL _LSCopyItemInfoForURL _UTTypeCreatePreferredIdentifierForTag _UTTypeConformsTo _UTTypeCopyDeclaration"
	"src/frameworks/ApplicationServices/HIServices/HIServices|_GetNextProcess _GetProcessInformation _GetFrontProcess _GetProcessForPID _GetCurrentProcess _SameProcess _PasteboardCreate _PasteboardCopyItemFlavorData _PasteboardPutItemFlavor"
	"src/external/corefoundation/CoreFoundation|_CFPasteboardCreate _CFPasteboardCopyData _CFPasteboardSetData _CFPasteboardPromiseData"
	"src/frameworks/ApplicationServices/QD/QD|_NewGWorld _SetRect _NewRgn _CopyBits"
	"src/external/security/OSX/Security|_AuthorizationCreate _AuthorizationCopyRights _AuthorizationExecuteWithPrivileges _AuthorizationFree _AuthorizationMakeExternalForm _AuthorizationCreateFromExternalForm"
	"src/external/configd/SystemConfiguration.fproj/SystemConfiguration|_SCDynamicStoreCopyProxies _SCDynamicStoreCreate _SCDynamicStoreCopyValue _SCDynamicStoreCopyComputerName"
	"src/frameworks/Accelerate/vecLib/vDSP/libvDSP.dylib|_vDSP_vadd _vDSP_sve _vDSP_dotpr _vDSP_create_fftsetup _vDSP_fft_zip"
	"src/frameworks/Accelerate/vecLib/BLAS/libBLAS.dylib|_cblas_sdot _cblas_sgemv"
	"src/frameworks/Accelerate/vImage/vImage|_vImageConvert_Planar8toPlanarF")
foreach (entry IN LISTS contract)
	string(REPLACE "|" ";" entry "${entry}")
	list(GET entry 0 library)
	list(GET entry 1 names)
	separate_arguments(names)
	slice_file(file ${library})
	run(symbols "${nm}" -m -arch ppc "${file}")
	foreach (symbol IN LISTS names)
		if (NOT symbols MATCHES "external ${symbol}\n")
			fail("${library} (ppc) does not define ${symbol}")
		endif ()
	endforeach ()
endforeach ()

# 5a. The float functions of libm that call their double counterpart do not call themselves (GCC can turn the
# double function rounded to float into a call of the float function)
slice_file(libm src/libm/libsystem_m.dylib)
run(text "${otool}" -arch ppc -tV "${libm}")
foreach (function IN ITEMS _sqrtf _cbrtf _powf _erff _erfcf _lgammaf _tgammaf)
	if (text MATCHES "\n${function}:\n[0-9a-f]+\tb\t${function}\n")
		fail("libsystem_m (ppc): ${function} branches to itself")
	endif ()
endforeach ()
# and sincos, a sin and a cos of the same argument (which GCC can turn into a call of sincos), does not call itself
string(FIND "${text}" "\n_sincos:\n" sincos_at)
if (sincos_at EQUAL -1)
	fail("libsystem_m (ppc) has no sincos")
endif ()
math(EXPR sincos_at "${sincos_at} + 10")
string(SUBSTRING "${text}" ${sincos_at} 800 sincos_text)
# up to the next function
string(REGEX REPLACE "\n_[A-Za-z0-9_$]+:\n.*" "" sincos_text "${sincos_text}")
if (sincos_text MATCHES "\tbl?\t_sincos\n")
	fail("libsystem_m (ppc): sincos calls itself")
endif ()

# 5b. OpenGL's ppc slice has the API of Mac OS X 10.5: CGL without the later functions (IOSurface is 10.6), and
# only the gl* functions that 10.5 exported (src/frameworks/OpenGL/gen/gl-exports-10.5.txt). It reaches the host's
# libGL at run time, and does not re-export its wrapper, which has every gl* name of the host.
slice_file(opengl src/frameworks/OpenGL/OpenGL)
run(symbols "${nm}" -m -arch ppc "${opengl}")
foreach (symbol IN ITEMS _CGLChoosePixelFormat _CGLCreateContext _CGLSetCurrentContext _CGLFlushDrawable _CGLSetFullScreen
		_CGLLockContext _glClear _glBegin _glDrawArrays _glGenFramebuffersEXT _glSwapAPPLE
		_glFlushRenderAPPLE _glFinishRenderAPPLE)
	if (NOT symbols MATCHES "external ${symbol}\n")
		fail("OpenGL (ppc) does not define ${symbol}")
	endif ()
endforeach ()
foreach (symbol IN ITEMS _CGLTexImageIOSurface2D _CGLReadbackIOSurface _CGLGetShareGroup _CGLSetFullScreenOnDisplay)
	if (symbols MATCHES "external ${symbol}\n")
		fail("OpenGL (ppc) defines ${symbol}, which Mac OS X 10.5 did not have")
	endif ()
endforeach ()
file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/../src/frameworks/OpenGL/gen/gl-exports-10.5.txt" exported_10_5 REGEX "^gl")
string(REGEX MATCHALL "\\) external _gl[A-Z][A-Za-z0-9_]*" exports "${symbols}")
set(gl_count 0)
foreach (export IN LISTS exports)
	string(REGEX REPLACE "^.* external _" "" name "${export}")
	if (NOT name IN_LIST exported_10_5)
		fail("OpenGL (ppc) exports ${name}, which Mac OS X 10.5 did not")
	endif ()
	math(EXPR gl_count "${gl_count} + 1")
endforeach ()
if (gl_count LESS 900)
	fail("OpenGL (ppc) exports only ${gl_count} gl* functions")
endif ()
run(loads "${otool}" -L -arch ppc "${opengl}")
if (loads MATCHES "/usr/lib/native/libGL.dylib")
	fail("OpenGL (ppc) loads the host's libGL wrapper at link time")
endif ()

# 5c. CoreText's ppc slice leaves out the functions that take a Block (no PPC Mac had Blocks)
slice_file(coretext src/external/cocotron/CoreText/CoreText)
run(symbols "${nm}" -m -arch ppc "${coretext}")
foreach (symbol IN ITEMS _CTFontManagerRegisterFontURLs _CTFontManagerRegisterFontDescriptors _CTLineEnumerateCaretOffsets
		_CTFontShapeGlyphs _CTLineDecorationApplyWithBlock)
	if (symbols MATCHES "external ${symbol}\n")
		fail("CoreText (ppc) defines ${symbol}, which takes a Block")
	endif ()
endforeach ()

# 5d. /usr/lib/libgcc_s.1.dylib re-exports the GCC runtime that is installed under its private name; libstdc++.6
# re-exports libc++abi, as its other slices do, and the C++ code of the slice (ICU) runs on libc++: the process has one
# C++ runtime, whose thread-local storage is libSystem's
run(shim "${otool}" -L -arch ppc "${BUILD_DIR}/src/external/libstdcxx/ppc/libgcc_s.1.dylib")
if (NOT shim MATCHES "/usr/lib/darling/libdarling_gcc_s.1.dylib")
	fail("libgcc_s.1.dylib (ppc) does not load the private GCC runtime")
endif ()
run(stdcxx "${otool}" -L -arch ppc "${BUILD_DIR}/src/external/libstdcxx/ppc/libstdc++.6.dylib")
if (NOT stdcxx MATCHES "/usr/lib/libc\\+\\+abi.dylib" OR stdcxx MATCHES "libdarling_stdcxx")
	fail("libstdc++.6 (ppc) does not re-export libc++abi")
endif ()
run(cxx "${otool}" -L -arch ppc "${BUILD_DIR}/src/external/libcxx/ppc/libc++.1.dylib")
if (NOT cxx MATCHES "/usr/lib/libc\\+\\+abi.dylib")
	fail("libc++ (ppc) does not re-export libc++abi")
endif ()
slice_file(icucore src/external/icu/darling/libicucore.A.dylib)
run(icu "${otool}" -L -arch ppc "${icucore}")
if (NOT icu MATCHES "/usr/lib/libc\\+\\+.1.dylib" OR icu MATCHES "libdarling_(stdcxx|gcc_s)")
	fail("ICU (ppc) does not run on libc++ alone")
endif ()
foreach (library libcxx/ppc/libc++.1.dylib libcxxabi/ppc/libc++abi.dylib icu/darling/ppc/libicucore.A.dylib)
	run(symbols "${nm}" -m "${BUILD_DIR}/src/external/${library}")
	if (symbols MATCHES "\\(__TEXT,__text\\) [a-z ]*external ___emutls_get_address")
		fail("${library} (ppc) has a thread-local storage runtime of its own")
	endif ()
endforeach ()

# 5e. LaunchCFMApp is position independent (MH_PIE), so Linux hosts with default vm.mmap_min_addr and 16 KiB
# pages can slide it instead of trying to map the text segment at 0x1000.
set(launchcfmapp "${BUILD_DIR}/src/frameworks/Carbon/LaunchCFMApp/ppc/LaunchCFMApp")
if (NOT EXISTS "${launchcfmapp}")
	fail("LaunchCFMApp (ppc) was not built")
endif ()
file(READ "${launchcfmapp}" launch_magic OFFSET 0 LIMIT 4 HEX)
if (NOT launch_magic STREQUAL "feedface")
	fail("LaunchCFMApp (ppc) is not a thin big-endian 32-bit Mach-O (magic 0x${launch_magic})")
endif ()
file(READ "${launchcfmapp}" launch_flags OFFSET 24 LIMIT 4 HEX)
string(LENGTH "${launch_flags}" launch_flags_len)
if (NOT launch_flags_len EQUAL 8)
	fail("LaunchCFMApp (ppc) header is truncated")
endif ()
math(EXPR launch_pie "0x${launch_flags} & 0x00200000")
if (launch_pie EQUAL 0)
	fail("LaunchCFMApp (ppc) is not PIE (flags 0x${launch_flags})")
endif ()

# 6. Adding the slice again leaves the file as it was (there is no fat file to add it to in THIN mode)
if (THIN)
	message(STATUS "ppc-slice: ok (thin)")
	return()
endif ()
set(scratch "${BUILD_DIR}/ppc-slice-test")
file(REMOVE_RECURSE "${scratch}")
file(MAKE_DIRECTORY "${scratch}")
file(COPY "${libsystem}" DESTINATION "${scratch}")
run(thin "${lipo}" "${scratch}/libSystem.B.dylib" -thin ppc -output "${scratch}/thin-ppc")
run(before "${lipo}" -archs "${scratch}/libSystem.B.dylib")
# (the file holds that slice already, so it is not written, and its time stays)
file(TIMESTAMP "${scratch}/libSystem.B.dylib" linked "%s")
execute_process(COMMAND "${CMAKE_COMMAND}" -E sleep 1.1)
foreach (round RANGE 1 2)
	execute_process(COMMAND "${CMAKE_COMMAND}" -DLIPO=${lipo} "-DFAT=${scratch}/libSystem.B.dylib" "-DPPC=${scratch}/thin-ppc"
		-P "${MERGE_SCRIPT}" RESULT_VARIABLE rc ERROR_VARIABLE error)
	if (NOT rc EQUAL 0)
		fail("merge-slice failed in round ${round}: ${error}")
	endif ()
endforeach ()
run(after "${lipo}" -archs "${scratch}/libSystem.B.dylib")
file(TIMESTAMP "${scratch}/libSystem.B.dylib" merged "%s")
if (NOT linked STREQUAL merged)
	fail("merge-slice wrote a file that already had the slice")
endif ()
if (NOT before STREQUAL after)
	fail("merge-slice changed the slices: ${before} -> ${after}")
endif ()
file(REMOVE_RECURSE "${scratch}")

message(STATUS "ppc-slice: ok")

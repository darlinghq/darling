# Copyright (C) 2026 Lubos Dolezel
#
# A 32-bit PowerPC slice for a whitelist of libraries.
#
# Clang has no Darwin/PowerPC support, so the ppc slice is not one of the DARLING_ARCHS (every
# component that loops over those, or passes `-arch` to clang, ignores it by construction). It is
# built beside them from the same sources with a GCC cross toolchain (powerpc-apple-darwin8-*),
# opt-in through DARLING_PPC (off by default; nothing below is evaluated then), and only for the
# libraries that call darling_ppc_library() and darling_ppc_merge() in their CMakeLists.txt:
#
#   if (DARLING_PPC)
#       darling_ppc_library(system_foo SOURCES ... INSTALL_NAME /usr/lib/system/libsystem_foo.dylib)
#       darling_ppc_merge(system_foo system_foo)
#   endif ()
#
# Tools used, and where they come from:
#   compiler, assembler        the GCC toolchain in DARLING_PPC_TOOLCHAIN (gcc, as, ar, ranlib)
#   linker                     Darling's own ld64, built from src/external/cctools-port
#   lipo (merging the slice)   the toolchain's lipo, unless DARLING_PPC_LIPO names another one

if (NOT DARLING_PPC)
	return()
endif ()

set(DARLING_PPC_TOOLCHAIN "" CACHE PATH
	"Directory of the powerpc-apple-darwin8 GCC cross toolchain (the one that contains bin/powerpc-apple-darwin8-gcc)")
set(DARLING_PPC_TRIPLE "powerpc-apple-darwin8" CACHE STRING "Tool prefix of the ppc toolchain")
set(DARLING_PPC_DEPLOYMENT_TARGET "10.5" CACHE STRING "Minimum Mac OS X version of the ppc slice (what the images declare)")
# The headers hide the interfaces newer than the version the code is compiled for. The libraries of the
# ppc slice are built against the same interfaces as the other slices (the ones of the SDK in the tree)
# and only declare the older deployment target, so that is the version the compiler is given.
set(DARLING_PPC_HEADER_VERSION "10.15" CACHE STRING "Mac OS X version whose interfaces the ppc slice is compiled against")
set(DARLING_PPC_LIPO "" CACHE FILEPATH "lipo used to add the ppc slice to the fat files (default: the toolchain's)")

if (NOT DARLING_PPC_TOOLCHAIN)
	message(FATAL_ERROR "DARLING_PPC is ON but DARLING_PPC_TOOLCHAIN is not set; point it at the extracted "
		"powerpc-apple-darwin8 GCC toolchain (the directory with bin/${DARLING_PPC_TRIPLE}-gcc)")
endif ()

set(DARLING_PPC_GCC "${DARLING_PPC_TOOLCHAIN}/bin/${DARLING_PPC_TRIPLE}-gcc")
if (NOT EXISTS "${DARLING_PPC_GCC}")
	message(FATAL_ERROR "DARLING_PPC_TOOLCHAIN: ${DARLING_PPC_GCC} does not exist")
endif ()
if (NOT DARLING_PPC_LIPO)
	set(DARLING_PPC_LIPO "${DARLING_PPC_TOOLCHAIN}/bin/${DARLING_PPC_TRIPLE}-lipo")
endif ()
set(DARLING_PPC_GXX "${DARLING_PPC_TOOLCHAIN}/bin/${DARLING_PPC_TRIPLE}-g++")
set(DARLING_PPC_AR "${DARLING_PPC_TOOLCHAIN}/bin/${DARLING_PPC_TRIPLE}-ar")
set(DARLING_PPC_RANLIB "${DARLING_PPC_TOOLCHAIN}/bin/${DARLING_PPC_TRIPLE}-ranlib")

# Darling's ld64 is one binary for every architecture; it is selected with -arch.
set(DARLING_PPC_LD "${CMAKE_BINARY_DIR}/src/external/cctools-port/cctools/ld64/src/${APPLE_TARGET_TRIPLET_PRIMARY}-ld")

# GCC's own headers (stddef.h, stdarg.h, ...); -nostdinc drops them together with the default SDK.
execute_process(COMMAND "${DARLING_PPC_GCC}" -print-file-name=include
	OUTPUT_VARIABLE DARLING_PPC_GCC_INCLUDE OUTPUT_STRIP_TRAILING_WHITESPACE)
get_filename_component(DARLING_PPC_GCC_INCLUDE "${DARLING_PPC_GCC_INCLUDE}" ABSOLUTE)

# The toolchain's static libgcc, which has the arithmetic helpers GCC calls for 64-bit integers. They are
# not taken from libcompiler_rt: it hides them from images that target Mac OS X before 10.6, as the
# system of that time had them in a static library.
execute_process(COMMAND "${DARLING_PPC_GCC}" -print-libgcc-file-name
	OUTPUT_VARIABLE DARLING_PPC_LIBGCC OUTPUT_STRIP_TRAILING_WHITESPACE)

# The ppc compiles are custom commands, which RULE_LAUNCH_COMPILE does not reach, so ccache is put in front of them here.
set(DARLING_PPC_LAUNCHER "")
if (CCACHE_PROGRAM AND NOT DARLING_NO_CCACHE)
	set(DARLING_PPC_LAUNCHER "${CCACHE_PROGRAM}")
endif ()

set(DARLING_PPC_COMPAT_HEADER "${CMAKE_SOURCE_DIR}/cmake/ppc/darling-gcc-compat.h")
set(DARLING_PPC_MERGE_SCRIPT "${CMAKE_SOURCE_DIR}/cmake/ppc/merge-slice.cmake")
# The start file of the libraries, Csu's dylib1.10.5.o: the lazy binding glue (dyld_stub_binding_helper), which
# enters dyld through the image's __dyld section
# (not for a library that has its own, which sets DARLING_PPC_NO_START_FILE in its directory: libdyld)
set(DARLING_PPC_DYLIB_START "$<TARGET_PROPERTY:dylib1.10.5_ppc,PPC_FILE>")

# The routines GCC calls to save and restore registers in function prologues and epilogues. Each
# image carries its own copy of them (they are private to it), so they are built into every library
# of the slice; the sources are those of libcompiler_rt.
set(_darling_ppc_helper_dir "${CMAKE_SOURCE_DIR}/src/external/compiler-rt/lib/builtins/ppc")
set(DARLING_PPC_PRIVATE_HELPERS
	"${_darling_ppc_helper_dir}/saveFP.S" "${_darling_ppc_helper_dir}/restFP.S"
	"${_darling_ppc_helper_dir}/saveGPR.S" "${_darling_ppc_helper_dir}/restGPR.S")

# The checks of the built slice, run with ctest
add_test(NAME ppc_slice
	COMMAND "${CMAKE_COMMAND}"
		"-DTOOLCHAIN_BIN=${DARLING_PPC_TOOLCHAIN}/bin" "-DTRIPLE=${DARLING_PPC_TRIPLE}"
		"-DBUILD_DIR=${CMAKE_BINARY_DIR}" "-DMERGE_SCRIPT=${DARLING_PPC_MERGE_SCRIPT}"
		-P "${CMAKE_SOURCE_DIR}/tests/ppc-slice.cmake")

# The same checks on the thin ppc files of a build of ppc-slices, which has no fat files (see ppc-slices.manifest)
add_test(NAME ppc_slice_thin
	COMMAND "${CMAKE_COMMAND}"
		"-DTOOLCHAIN_BIN=${DARLING_PPC_TOOLCHAIN}/bin" "-DTRIPLE=${DARLING_PPC_TRIPLE}"
		"-DBUILD_DIR=${CMAKE_BINARY_DIR}" -DTHIN=ON "-DMANIFEST=${CMAKE_BINARY_DIR}/ppc-slices.manifest"
		-P "${CMAKE_SOURCE_DIR}/tests/ppc-slice.cmake")

# That mode, on a tree of files written by tests/ppc-slice-thin/fixture.py, good and broken
add_test(NAME ppc_slice_thin_fixture
	COMMAND "${CMAKE_COMMAND}" "-DDARLING_SOURCE=${CMAKE_SOURCE_DIR}"
		"-DTOOLCHAIN_BIN=${DARLING_PPC_TOOLCHAIN}/bin" "-DTRIPLE=${DARLING_PPC_TRIPLE}"
		"-DWORK=${CMAKE_BINARY_DIR}/ppc-slice-thin-test" -P "${CMAKE_SOURCE_DIR}/tests/ppc-slice-thin.cmake")
set_tests_properties(ppc_slice_thin_fixture PROPERTIES SKIP_REGULAR_EXPRESSION "ppc-slice-thin: skipped")

# Configures a project of stand-in targets and checks the aggregate targets (ppc-slices, ppc-slices-merged)
add_test(NAME ppc_aggregate_targets
	COMMAND "${CMAKE_COMMAND}" "-DDARLING_SOURCE=${CMAKE_SOURCE_DIR}" "-DWORK=${CMAKE_BINARY_DIR}/ppc-aggregate-test"
		-P "${CMAKE_SOURCE_DIR}/tests/ppc-aggregate.cmake")

# The ppc32 layouts of the host-library descriptions (src/startup/mldr/emu/hostlib), which the bridge of mldr converts
# the data of PowerPC programs with, checked against this compiler and the guest's headers (skipped for a library
# whose development headers the host does not have)
find_program(DARLING_PPC_PYTHON3 python3)
if (DARLING_PPC_PYTHON3)
	# every fat file of the manifest is given its ppc slice back by the link that writes it
	if (CMAKE_GENERATOR STREQUAL "Ninja")
		add_test(NAME ppc_merge_after_link
			COMMAND "${DARLING_PPC_PYTHON3}" "${CMAKE_SOURCE_DIR}/tests/ppc-merge-after-link.py" "${CMAKE_BINARY_DIR}")
	endif ()

	set(_darling_ppc_hostlib "${CMAKE_SOURCE_DIR}/src/startup/mldr/emu/hostlib")
	# the SDK of the source tree and its generated headers (DARLING_SDK_RELATIVE_PATH, which src/ sets after this)
	set(_darling_ppc_sdk "Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk")
	foreach (_lib IN ITEMS FreeType fontconfig png jpeg gif tiff X11 XRandR Xi Xcursor Xext xkbfile EGL dbus pulse ffmpeg)
		add_test(NAME ppc_hostlib_layout_${_lib}
			COMMAND "${DARLING_PPC_PYTHON3}" "${_darling_ppc_hostlib}/hostlib-ppc-check.py"
				"${_darling_ppc_hostlib}/${_lib}.hostlib" "${_darling_ppc_hostlib}/gen/${_lib}.c" --
				"${DARLING_PPC_GCC}" -mcpu=G3 -std=gnu11 -nostdinc -isystem "${DARLING_PPC_GCC_INCLUDE}"
				-isystem "${CMAKE_SOURCE_DIR}/cmake/ppc/include" -include "${DARLING_PPC_COMPAT_HEADER}"
				"-I${CMAKE_SOURCE_DIR}/${_darling_ppc_sdk}/usr/include"
				"-I${CMAKE_BINARY_DIR}/${_darling_ppc_sdk}/usr/include"
				"-I${CMAKE_SOURCE_DIR}/framework-include" -idirafter /usr/include)
		set_tests_properties(ppc_hostlib_layout_${_lib} PROPERTIES SKIP_RETURN_CODE 77)
	endforeach ()
endif ()

# Every thin ppc slice of a build of ppc-slices, loaded the way dlopen(RTLD_NOW) loads it: the libraries it needs have to
# have ppc images, and what it leaves for run time has to be defined by an image it loads (known gaps: allow.txt)
if (DARLING_PPC_PYTHON3)
	add_test(NAME ppc_undefined_symbols
		COMMAND "${DARLING_PPC_PYTHON3}" "${CMAKE_SOURCE_DIR}/tests/ppc-undefined-symbols/ppc-undefined-symbols.py"
			"--manifest=${CMAKE_BINARY_DIR}/ppc-slices.manifest" "--toolchain-bin=${DARLING_PPC_TOOLCHAIN}/bin"
			"--triple=${DARLING_PPC_TRIPLE}" "--allow=${CMAKE_SOURCE_DIR}/tests/ppc-undefined-symbols/allow.txt"
			"--extra" "${CMAKE_BINARY_DIR}/src/external/libstdcxx/ppc/prebuilt/libgcc_s.1.1.dylib")
	# its two failure modes: what a library that is left out would define is found missing, and a listed gap that is not
	# there is stale
	add_test(NAME ppc_undefined_symbols_unlisted
		COMMAND "${DARLING_PPC_PYTHON3}" "${CMAKE_SOURCE_DIR}/tests/ppc-undefined-symbols/ppc-undefined-symbols.py"
			"--manifest=${CMAKE_BINARY_DIR}/ppc-slices.manifest" "--toolchain-bin=${DARLING_PPC_TOOLCHAIN}/bin"
			"--triple=${DARLING_PPC_TRIPLE}"
			"--without" "/usr/lib/system/libsystem_platform.dylib"
			"--extra" "${CMAKE_BINARY_DIR}/src/external/libstdcxx/ppc/prebuilt/libgcc_s.1.1.dylib")
	file(READ "${CMAKE_SOURCE_DIR}/tests/ppc-undefined-symbols/allow.txt" _darling_ppc_allow)
	file(WRITE "${CMAKE_BINARY_DIR}/ppc-undefined-symbols-stale.txt"
		"${_darling_ppc_allow}/usr/lib/libSystem.B.dylib _darling_no_such_symbol\n")
	add_test(NAME ppc_undefined_symbols_stale
		COMMAND "${DARLING_PPC_PYTHON3}" "${CMAKE_SOURCE_DIR}/tests/ppc-undefined-symbols/ppc-undefined-symbols.py"
			"--manifest=${CMAKE_BINARY_DIR}/ppc-slices.manifest" "--toolchain-bin=${DARLING_PPC_TOOLCHAIN}/bin"
			"--triple=${DARLING_PPC_TRIPLE}" "--allow=${CMAKE_BINARY_DIR}/ppc-undefined-symbols-stale.txt"
			"--extra" "${CMAKE_BINARY_DIR}/src/external/libstdcxx/ppc/prebuilt/libgcc_s.1.1.dylib")
	# The constant string literals of the ppc sources that are not ASCII and do not use darling-ustring.h (GCC would
	# store them as 8-bit strings of their UTF-8 bytes), and the check itself on a file of known literals
	add_test(NAME ppc_nonascii_literals
		COMMAND "${DARLING_PPC_PYTHON3}" "${CMAKE_SOURCE_DIR}/tests/ppc-nonascii-literals/ppc-nonascii-literals.py"
			"--list=${CMAKE_BINARY_DIR}/ppc-sources.txt")
	add_test(NAME ppc_nonascii_literals_fixture
		COMMAND "${DARLING_PPC_PYTHON3}" "${CMAKE_SOURCE_DIR}/tests/ppc-nonascii-literals/ppc-nonascii-literals.py"
			"${CMAKE_SOURCE_DIR}/tests/ppc-nonascii-literals/fixture.m")
	set_tests_properties(ppc_nonascii_literals_fixture PROPERTIES PASS_REGULAR_EXPRESSION "\n8 non-ASCII literals in 1 files")
	set_tests_properties(ppc_undefined_symbols_unlisted PROPERTIES PASS_REGULAR_EXPRESSION "\n    _[^\n]*\n")
	set_tests_properties(ppc_undefined_symbols_stale PROPERTIES PASS_REGULAR_EXPRESSION " [1-9][0-9]* stale allow entries")
endif ()

message(STATUS "ppc slice: GCC ${DARLING_PPC_GCC}, lipo ${DARLING_PPC_LIPO}, ld64 ${DARLING_PPC_LD}")

# The DEPFILE paths the functions below pass are absolute, as the NEW behaviour of CMP0116 expects
cmake_policy(PUSH)
cmake_policy(SET CMP0116 NEW)
include("${CMAKE_CURRENT_LIST_DIR}/darling_interface.cmake")

# Flags every ppc compile gets. The code is position independent, as dylibs on Darwin/ppc are.
set(DARLING_PPC_C_FLAGS
	-std=gnu11 -O2 -g -fPIC -fno-common -fno-strict-aliasing -w
	# G3 code: no AltiVec (GCC turns it on by default for a 10.5 or later target), so that the slice runs on a G3
	-mcpu=G3 -mno-altivec
	-mmacosx-version-min=${DARLING_PPC_HEADER_VERSION}
	-Wa,-force_cpusubtype_ALL
	-Wno-error=implicit-function-declaration -Wno-error=implicit-int
	-Wno-error=int-conversion -Wno-error=incompatible-pointer-types
	-nostdinc -isystem "${DARLING_PPC_GCC_INCLUDE}" -isystem "${CMAKE_SOURCE_DIR}/cmake/ppc/include"
	-include "${DARLING_PPC_COMPAT_HEADER}")

# The same for C++, with exceptions and run-time type information, as clang compiles the C++ code of the other slices
# by default. A library whose other slices are built without them (-fno-exceptions, -fno-rtti) says so in its ppc
# options too. The C++ library is the tree's libc++ (src/external/libcxx), whose ppc slice is /usr/lib/libc++.1.dylib:
# its headers come before the C headers, which it wraps.
set(DARLING_PPC_CXX_FLAGS ${DARLING_PPC_C_FLAGS})
list(TRANSFORM DARLING_PPC_CXX_FLAGS REPLACE "^-std=gnu11$" "-std=gnu++14")
list(APPEND DARLING_PPC_CXX_FLAGS -fexceptions -frtti -nostdinc++ "-I${CMAKE_SOURCE_DIR}/src/external/libcxx/include")
# For the one library that is a C++ library of its own (DARLING_PPC_OWN_CXX_RUNTIME set in its directory), Apple
# libstdc++ 4.2.1: the C++ dialect of its other slices (C++14, as its CMakeLists), with exceptions and run-time type
# information, and only its own headers
set(DARLING_PPC_CXX_OWN_RUNTIME_FLAGS ${DARLING_PPC_C_FLAGS})
list(TRANSFORM DARLING_PPC_CXX_OWN_RUNTIME_FLAGS REPLACE "^-std=gnu11$" "-std=gnu++14")
list(APPEND DARLING_PPC_CXX_OWN_RUNTIME_FLAGS -fexceptions -frtti -nostdinc++)

# _darling_ppc_filter_flags(<out-var> <flags>)
#
# Per-file COMPILE_FLAGS are often a copy of the clang flags of the directory. Keeps what GCC
# understands: drops the clang-only options and the ones that name the slice or the SDK. That
# includes the options of one clang slice (-Xarch_<arch> <option>) and the CPU of the slices
# (-mcpu=, -mtune=, -march=; src/CMakeLists.txt adds -mcpu for arm64): GCC rejects them, and the
# ppc slice's own CPU options are its PPC_COMPILE_FLAGS, which are not filtered.
function(_darling_ppc_filter_flags out flags)
	separate_arguments(flags UNIX_COMMAND "${flags}")
	set(kept "")
	set(skip_next FALSE)
	foreach (flag IN LISTS flags)
		if (skip_next)
			set(skip_next FALSE)
		elseif (flag MATCHES "^-(target|arch|B|isysroot|Xclang|mllvm|resource-dir|Xarch_.+)$")
			set(skip_next TRUE)
		elseif (flag MATCHES "^-W" OR flag MATCHES "^--(start|end)-no-unused-arguments$" OR flag MATCHES "^-(fblocks|fno-objc-constant-literals|fobjc-.*|fno-objc-.*|fmodules.*|fno-modules.*|ggdb|g[0-9]?|O[0-9s]?|mcpu=.*|mtune=.*|march=.*)$")
		else ()
			list(APPEND kept "${flag}")
		endif ()
	endforeach ()
	set(${out} "${kept}" PARENT_SCOPE)
endfunction()

# The headers that the plain mig() calls of a directory write (mig.cmake), which its ppc sources include (job.h,
# notify_ipc.h): a build of the ppc slices alone builds none of the clang slices that would make them, so the directory
# gets one target for them, which every ppc compile waits for (see _darling_ppc_finalize).
function(_darling_ppc_mig_target)
	get_directory_property(mig_headers DARLING_MIG_PLAIN_HEADERS)
	if (NOT mig_headers)
		return()
	endif ()
	file(RELATIVE_PATH mig_rel "${CMAKE_BINARY_DIR}" "${CMAKE_CURRENT_BINARY_DIR}")
	string(MAKE_C_IDENTIFIER "ppc_mig_headers_${mig_rel}" mig_target)
	add_custom_target(${mig_target} DEPENDS ${mig_headers})
	set_property(GLOBAL APPEND PROPERTY DARLING_PPC_GENERATOR_TARGETS ${mig_target})
endfunction()

# _darling_ppc_compile(<out-var> <name> <sources> <definitions> <include directories> <options>)
#
# Compiles the sources with the ppc compiler, in the object files that <out-var> gets. What the
# calling directory (and its parents) compile with is used too: its include paths and -D
# definitions, minus the clang resource directory and the C++ library (C headers only), whose headers are clang's own, and what GCC
# defines by itself. Per-file COMPILE_FLAGS of the sources are honoured.
function(_darling_ppc_compile out name sources extra_defs extra_includes options)
	# One target per directory for the headers that its plain mig() calls write (see _darling_ppc_mig_target), made at the end
	# of the directory, when all the calls have been seen
	get_directory_property(mig_scheduled DARLING_PPC_MIG_SCHEDULED)
	if (NOT mig_scheduled)
		set_property(DIRECTORY PROPERTY DARLING_PPC_MIG_SCHEDULED TRUE)
		cmake_language(DEFER CALL _darling_ppc_mig_target)
	endif ()
	get_directory_property(dir_includes INCLUDE_DIRECTORIES)
	get_directory_property(dir_defs COMPILE_DEFINITIONS)
	set(includes "")
	foreach (dir IN LISTS extra_includes dir_includes)
		if (NOT dir MATCHES "/clang/|/libcxx/")
			list(APPEND includes "-I${dir}")
		endif ()
	endforeach ()
	set(defs "")
	foreach (def IN LISTS dir_defs extra_defs)
		string(REPLACE "'" "" def "${def}")
		if (NOT def MATCHES "^(__APPLE__|__MACH__|__DYNAMIC__|HAVE_PIPEWIRE(=.*)?|-W.*)$")
			if (def MATCHES "^-D")
				list(APPEND defs "${def}")
			else ()
				list(APPEND defs "-D${def}")
			endif ()
		endif ()
	endforeach ()

	set(object_dir "${CMAKE_CURRENT_BINARY_DIR}/ppc/${name}.dir")
	set(objects "")
	foreach (source IN LISTS sources)
		get_filename_component(source_abs "${source}" ABSOLUTE)
		file(RELATIVE_PATH source_rel "${CMAKE_CURRENT_SOURCE_DIR}" "${source_abs}")
		string(MAKE_C_IDENTIFIER "${source_rel}" source_id)
		set(object "${object_dir}/${source_id}.o")
		set(depfile "${object}.d")
		get_source_file_property(file_flags "${source_abs}" COMPILE_FLAGS)
		if (file_flags)
			_darling_ppc_filter_flags(file_flags "${file_flags}")
		else ()
			set(file_flags "")
		endif ()
		# flags only the ppc compile takes, as they are (the filter above drops -O options, for one)
		get_source_file_property(ppc_only_flags "${source_abs}" PPC_COMPILE_FLAGS)
		if (ppc_only_flags)
			separate_arguments(ppc_only_flags UNIX_COMMAND "${ppc_only_flags}")
			list(APPEND file_flags ${ppc_only_flags})
		endif ()
		get_filename_component(source_ext "${source}" EXT)
		if (NOT source_ext MATCHES "\\.[sS]$")
			set_property(GLOBAL APPEND PROPERTY DARLING_PPC_SOURCES "${source_abs}")
		endif ()
		set(language "")
		set(compiler "${DARLING_PPC_GCC}")
		set(language_flags ${DARLING_PPC_C_FLAGS})
		set(src_options ${options})
		if (source_ext MATCHES "\\.[sS]$")
			set(language -x assembler-with-cpp)
			# an assembly file does not get the force-included C headers of the library
			set(src_options "")
			set(skip_include FALSE)
			foreach (option IN LISTS options)
				if (skip_include)
					set(skip_include FALSE)
				elseif (option STREQUAL "-include")
					set(skip_include TRUE)
				else ()
					list(APPEND src_options "${option}")
				endif ()
			endforeach ()
		elseif (source_ext MATCHES "\\.(cpp|cc|cxx)$")
			set(compiler "${DARLING_PPC_GXX}")
			set(language_flags ${DARLING_PPC_CXX_FLAGS})
			if (DARLING_PPC_OWN_CXX_RUNTIME)
				set(language_flags ${DARLING_PPC_CXX_OWN_RUNTIME_FLAGS})
			endif ()
		elseif (source_ext STREQUAL ".mm")
			set(compiler "${DARLING_PPC_GXX}")
			set(language_flags ${DARLING_PPC_CXX_FLAGS})
			# No sibling calls in Objective-C++: GCC's Objective-C++ front end does not mark the struct objc_super
			# of a message to super as having its address taken, so at -O2 a [super ...] in tail position becomes
			# a branch to objc_msgSendSuper after the frame holding that struct is popped. The messenger (or the
			# lazy binding of its stub) then reuses that stack and reads a garbage receiver and class. The
			# Objective-C front end gets this right, so .m files keep the optimization.
			set(language -x objective-c++ -fnext-runtime -fobjc-exceptions -fno-optimize-sibling-calls)
		elseif (source_ext STREQUAL ".m")
			set(language -x objective-c -fnext-runtime -fobjc-exceptions)
		endif ()
		get_source_file_property(percent_registers "${source_abs}" PPC_PERCENT_REGISTERS)
		if (percent_registers AND language)
			# Assembly written for the GNU assembler (registers as %r3, statements separated by ;): the Mach-O
			# assembler wants r3, and takes ; for a comment. The file is preprocessed, the registers and
			# separators are rewritten, and the result is assembled.
			add_custom_command(OUTPUT "${object}"
				COMMAND "${CMAKE_COMMAND}" -E make_directory "${object_dir}"
				COMMAND sh -c "\"$0\" \"$@\" -E -P -x assembler-with-cpp \"${source_abs}\" | sed -E 's/%([rfv]*[0-9]+)/\\1/g; s/;/\\n/g' > \"${object}.s\"" "${compiler}" ${language_flags} ${defs} ${includes} ${src_options} ${file_flags}
				COMMAND "${compiler}" ${language_flags} -x assembler -c "${object}.s" -o "${object}"
				DEPENDS "${source_abs}" ${PPCLIB_COMPILE_DEPENDS}
				COMMENT "Building ppc object ${source}"
				VERBATIM)
		else ()
		add_custom_command(OUTPUT "${object}"
			COMMAND "${CMAKE_COMMAND}" -E make_directory "${object_dir}"
			COMMAND ${DARLING_PPC_LAUNCHER} "${compiler}" ${language_flags} ${defs} ${includes}
				${src_options} ${file_flags} ${language}
				-MD -MF "${depfile}" -MT "${object}" -c "${source_abs}" -o "${object}"
			DEPENDS "${source_abs}" ${PPCLIB_COMPILE_DEPENDS}
			DEPFILE "${depfile}"
			COMMENT "Building ppc object ${source}"
			VERBATIM)
		endif ()
		list(APPEND objects "${object}")
	endforeach ()
	set(${out} "${objects}" PARENT_SCOPE)
endfunction()

# _darling_ppc_track(<list> <target>...)
#
# Records targets of the slice in the global list DARLING_PPC_<list>, for _darling_ppc_finalize():
#   SLICE_TARGETS     <name>_ppc, the thin slice: what ppc-slices builds
#   COMPILE_TARGETS   the targets that run the ppc compiler (<name>_ppc, <name>_ppc_firstpass, <name>_ppc_objects)
#   MERGE_TARGETS     <name>_ppc_merge: what ppc-slices-merged builds
#   MANIFEST_ENTRIES  a line of ppc-slices.manifest for each merge (see _darling_ppc_finalize)
function(_darling_ppc_track list)
	set_property(GLOBAL APPEND PROPERTY DARLING_PPC_${list} ${ARGN})
endfunction()

# _darling_ppc_link_dep(<out-var> <ppc library>): what a ppc link that takes in <ppc library> depends on: its
# interface file when it has one (PPC_INTERFACE), otherwise its file (a prebuilt library).
function(_darling_ppc_link_dep out lib)
	set(${out} "$<IF:$<BOOL:$<TARGET_PROPERTY:${lib}_ppc,PPC_INTERFACE>>,$<TARGET_PROPERTY:${lib}_ppc,PPC_INTERFACE>,$<TARGET_PROPERTY:${lib}_ppc,PPC_FILE>>" PARENT_SCOPE)
endfunction()

# darling_ppc_library(<name>
#     SOURCES <file>...              C and assembly sources (relative to the calling directory)
#     [COMPILE_DEPENDS <file>...]    files every compile waits for (the stamps of darling_ppc_mirror())
#     [DEFINITIONS <-DX>...]         added to the directory's definitions
#     [INCLUDE_DIRECTORIES <dir>...] searched before the directory's include directories
#     [COMPILE_OPTIONS <opt>...]
#     [LINK_OPTIONS <opt>...]        passed to ld64
#     [OUTPUT_NAME <file>]           default lib<name>.dylib
#     [INSTALL_NAME <path>] [COMPATIBILITY_VERSION <v>] [CURRENT_VERSION <v>]
#     [REEXPORT <ppc library>...]    the names of other darling_ppc_library() libraries (re-exported)
#     [LIBRARIES <ppc library>...]   other libraries to link (and to load at run time), with the libraries they
#                                    re-export
#     [FIRSTPASS_SIBLINGS <ppc library>...]
#                                    libraries that are linked circularly with this one, as with
#                                    add_circular(): linked in their first pass form
#     [STATIC_LIBGCC]                link the toolchain's libgcc.a (64-bit arithmetic helpers) into the image
#     [BUNDLE]                       a loadable bundle (MH_BUNDLE, with the start file bundle1.o) instead of a dylib: it has
#                                    no install name or versions
#     [ALLOW_UNDEFINED])             leave symbols of libraries that have no ppc build yet unresolved
#                                    (looked up at run time) instead of failing the link
#
# Builds ${CMAKE_CURRENT_BINARY_DIR}/ppc/<OUTPUT_NAME>, a thin ppc dylib, in the targets <name>_ppc
# and <name>_ppc_firstpass. The first pass leaves unresolved symbols alone (flat namespace); a
# library's siblings link to it, so that libraries that need each other can be linked at all. The
# final link resolves everything against the real libraries and fails on what is missing.
function(darling_ppc_library name)
	cmake_parse_arguments(PPCLIB "ALLOW_UNDEFINED;STATIC_LIBGCC;BUNDLE"
		"OUTPUT_NAME;INSTALL_NAME;COMPATIBILITY_VERSION;CURRENT_VERSION"
		"SOURCES;OBJECT_LIBRARIES;COMPILE_DEPENDS;DEFINITIONS;INCLUDE_DIRECTORIES;COMPILE_OPTIONS;LINK_OPTIONS;REEXPORT;LIBRARIES;FIRSTPASS_SIBLINGS"
		${ARGN})
	if (NOT PPCLIB_SOURCES AND NOT PPCLIB_OBJECT_LIBRARIES)
		message(FATAL_ERROR "darling_ppc_library(${name}): SOURCES or OBJECT_LIBRARIES is required")
	endif ()
	if (NOT PPCLIB_OUTPUT_NAME)
		set(PPCLIB_OUTPUT_NAME "lib${name}.dylib")
	endif ()
	if (NOT PPCLIB_COMPATIBILITY_VERSION)
		set(PPCLIB_COMPATIBILITY_VERSION 1.0.0)
	endif ()

	set(all_sources ${PPCLIB_SOURCES} ${DARLING_PPC_PRIVATE_HELPERS})
	if (name STREQUAL "CFNetwork")
		list(APPEND all_sources "${CMAKE_SOURCE_DIR}/src/frameworks/CoreServices/src/CFNetDiagnostics.c")
	endif ()
	set(start_file "${DARLING_PPC_DYLIB_START}")
	set(start_target dylib1.10.5_ppc)
	if (PPCLIB_BUNDLE)
		set(start_file "$<TARGET_PROPERTY:bundle1_ppc,PPC_FILE>")
		set(start_target bundle1_ppc)
	endif ()
	if (DARLING_PPC_NO_START_FILE)
		set(start_file "")
		set(start_target "")
	endif ()
	_darling_ppc_compile(objects ${name} "${all_sources}"
		"${PPCLIB_DEFINITIONS}" "${PPCLIB_INCLUDE_DIRECTORIES}" "${PPCLIB_COMPILE_OPTIONS}")
	# The objects of object libraries (darling_ppc_object_library()) defined before this call
	foreach (objlib IN LISTS PPCLIB_OBJECT_LIBRARIES)
		get_property(objlib_objects GLOBAL PROPERTY PPC_OBJECTS_${objlib})
		if (NOT objlib_objects)
			message(FATAL_ERROR "darling_ppc_library(${name}): ${objlib} has no ppc objects (not in DARLING_PPC_OBJECT_TARGETS, or defined later)")
		endif ()
		list(APPEND objects ${objlib_objects})
	endforeach ()

	_darling_ppc_object_list(object_list ${name} "${objects}")

	set(output "${CMAKE_CURRENT_BINARY_DIR}/ppc/${PPCLIB_OUTPUT_NAME}")
	set(firstpass_output "${CMAKE_CURRENT_BINARY_DIR}/ppc/firstpass/${PPCLIB_OUTPUT_NAME}")

	if (PPCLIB_BUNDLE)
		set(link_common -arch ppc -bundle -bind_at_load -macosx_version_min ${DARLING_PPC_DEPLOYMENT_TARGET})
	else ()
		set(link_common -arch ppc -dylib -bind_at_load -macosx_version_min ${DARLING_PPC_DEPLOYMENT_TARGET}
			-compatibility_version ${PPCLIB_COMPATIBILITY_VERSION})
		if (PPCLIB_INSTALL_NAME)
			list(APPEND link_common -install_name "${PPCLIB_INSTALL_NAME}")
		endif ()
		if (PPCLIB_CURRENT_VERSION)
			list(APPEND link_common -current_version ${PPCLIB_CURRENT_VERSION})
		endif ()
	endif ()

	set(extra_inputs "")
	set(extra_deps "")
	# The other libraries are named by their targets: they may be defined after this call, so their
	# files are read from the PPC_FILE target property when the build files are generated.
	set(extra_file_deps "")
	foreach (option IN LISTS PPCLIB_LINK_OPTIONS)
		if (IS_ABSOLUTE "${option}" AND EXISTS "${option}")
			list(APPEND extra_file_deps "${option}")
		endif ()
	endforeach ()
	# The libraries a library re-exports are linked with it: ld64 does not find them by their install names
	# (/usr/lib/system/...) in the build tree. They are the PPC_REEXPORTED_FILES of its target.
	# The link depends on the interface files of the libraries (PPC_INTERFACE, see darling_interface.cmake),
	# and on those of what they re-export (PPC_REEXPORTED_DEPS), rather than on their files.
	foreach (lib IN LISTS PPCLIB_LIBRARIES)
		_darling_ppc_link_dep(dep ${lib})
		list(APPEND extra_inputs "$<TARGET_PROPERTY:${lib}_ppc,PPC_FILE>" "$<GENEX_EVAL:$<TARGET_PROPERTY:${lib}_ppc,PPC_REEXPORTED_FILES>>")
		list(APPEND extra_file_deps "${dep}" "$<GENEX_EVAL:$<TARGET_PROPERTY:${lib}_ppc,PPC_REEXPORTED_DEPS>>")
		list(APPEND extra_deps ${lib}_ppc)
	endforeach ()
	set(reexported_files "")
	set(reexported_deps "")
	foreach (lib IN LISTS PPCLIB_REEXPORT)
		_darling_ppc_link_dep(dep ${lib})
		list(APPEND extra_inputs -reexport_library "$<TARGET_PROPERTY:${lib}_ppc,PPC_FILE>")
		list(APPEND extra_file_deps "${dep}")
		list(APPEND extra_deps ${lib}_ppc)
		list(APPEND reexported_files "$<TARGET_PROPERTY:${lib}_ppc,PPC_FILE>")
		list(APPEND reexported_deps "${dep}")
		# what that library re-exports in turn is re-exported through it, and found the same way
		list(APPEND extra_inputs "$<GENEX_EVAL:$<TARGET_PROPERTY:${lib}_ppc,PPC_REEXPORTED_FILES>>")
		list(APPEND extra_file_deps "$<GENEX_EVAL:$<TARGET_PROPERTY:${lib}_ppc,PPC_REEXPORTED_DEPS>>")
		list(APPEND reexported_files "$<GENEX_EVAL:$<TARGET_PROPERTY:${lib}_ppc,PPC_REEXPORTED_FILES>>")
		list(APPEND reexported_deps "$<GENEX_EVAL:$<TARGET_PROPERTY:${lib}_ppc,PPC_REEXPORTED_DEPS>>")
	endforeach ()
	set(sibling_inputs "")
	set(sibling_deps "")
	foreach (lib IN LISTS PPCLIB_FIRSTPASS_SIBLINGS)
		list(APPEND sibling_inputs "$<TARGET_PROPERTY:${lib}_ppc_firstpass,PPC_FILE>")
		list(APPEND sibling_deps ${lib}_ppc_firstpass)
	endforeach ()
	set(libgcc "")
	if (PPCLIB_STATIC_LIBGCC)
		set(libgcc "${DARLING_PPC_LIBGCC}")
	endif ()

	add_custom_command(OUTPUT "${firstpass_output}"
		COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/ppc/firstpass"
		COMMAND "${DARLING_PPC_LD}" ${link_common} -flat_namespace -undefined suppress
			${PPCLIB_LINK_OPTIONS} -o "${firstpass_output}" ${start_file} -filelist "${object_list}" ${libgcc}
		DEPENDS ${objects} "${DARLING_PPC_LD}" ${start_file}
		COMMENT "Linking ppc ${PPCLIB_OUTPUT_NAME} (first pass)"
		VERBATIM)
	add_custom_target(${name}_ppc_firstpass DEPENDS "${firstpass_output}")
	add_dependencies(${name}_ppc_firstpass ${APPLE_TARGET_TRIPLET_PRIMARY}-ld ${start_target})

	set(undefined_option "")
	if (PPCLIB_ALLOW_UNDEFINED)
		set(undefined_option -undefined dynamic_lookup)
	endif ()
	# The interface file is written only when it changes; a ppc image that links this library depends on it.
	# The libraries it re-exports need not be folded in: what links it names them itself (PPC_REEXPORTED_DEPS).
	# (none without the macho-interface tool: then what links it depends on its file)
	set(iface "")
	set(interface_args "")
	set(interface_tool "")
	if (TARGET macho-interface)
		set(iface "${CMAKE_BINARY_DIR}/interfaces/${name}_ppc.interface")
		darling_interface_command(interface_command "${iface}" "${output}")
		set(interface_args BYPRODUCTS "${iface}" COMMAND ${interface_command})
		set(interface_tool macho-interface)
	endif ()
	add_custom_command(OUTPUT "${output}"
		COMMAND "${DARLING_PPC_LD}" ${link_common} ${undefined_option} ${PPCLIB_LINK_OPTIONS}
			-o "${output}" ${start_file} -filelist "${object_list}" ${libgcc} ${sibling_inputs} ${extra_inputs}
		${interface_args}
		DEPENDS ${objects} "${DARLING_PPC_LD}" ${start_file} ${extra_file_deps}
		COMMENT "Linking ppc ${PPCLIB_OUTPUT_NAME}"
		VERBATIM COMMAND_EXPAND_LISTS)
	add_custom_target(${name}_ppc DEPENDS "${output}")
	add_dependencies(${name}_ppc ${APPLE_TARGET_TRIPLET_PRIMARY}-ld ${start_target} ${extra_deps} ${sibling_deps} ${interface_tool})
	foreach (objlib IN LISTS PPCLIB_OBJECT_LIBRARIES)
		add_dependencies(${name}_ppc ${objlib}_ppc_objects)
		add_dependencies(${name}_ppc_firstpass ${objlib}_ppc_objects)
	endforeach ()

	set_target_properties(${name}_ppc PROPERTIES PPC_FILE "${output}" PPC_REEXPORTED_FILES "${reexported_files}"
		PPC_INTERFACE "${iface}" PPC_REEXPORTED_DEPS "${reexported_deps}" PPC_INSTALL_NAME "${PPCLIB_INSTALL_NAME}")
	set_target_properties(${name}_ppc_firstpass PROPERTIES PPC_FILE "${firstpass_output}")
	_darling_ppc_track(SLICE_TARGETS ${name}_ppc)
	_darling_ppc_track(COMPILE_TARGETS ${name}_ppc ${name}_ppc_firstpass)
endfunction()

# Writes the objects to ${CMAKE_CURRENT_BINARY_DIR}/ppc/<name>.objects, one per line, and sets <var> to that file.
# A library can have more objects than fit in the one argument the shell gets a build command in (128 KiB on
# Linux, which a deep build directory reaches), so the link and archive commands read them from this file.
function(_darling_ppc_object_list var name objects)
	set(list_file "${CMAKE_CURRENT_BINARY_DIR}/ppc/${name}.objects")
	list(JOIN objects "\n" content)
	file(GENERATE OUTPUT "${list_file}" CONTENT "${content}\n")
	set(${var} "${list_file}" PARENT_SCOPE)
endfunction()

# darling_ppc_static_library(<name>
#     [SOURCES <file>...]            C and assembly sources, compiled as darling_ppc_library() compiles them
#     [OBJECT_LIBRARIES <name>...]   object libraries whose ppc objects are archived too (darling_ppc_object_library())
#     [COMPILE_DEPENDS <file>...] [DEFINITIONS <-DX>...] [INCLUDE_DIRECTORIES <dir>...] [COMPILE_OPTIONS <opt>...]
#     [OUTPUT_NAME <file>]           default lib<name>.a
#     [DEPENDS <target>...])         targets that have to be built first (generated sources)
#
# Archives ppc objects in ${CMAKE_CURRENT_BINARY_DIR}/ppc/<OUTPUT_NAME>, a static library for the ppc images that
# cannot load dylibs (dyld), in the target <name>_ppc. Unlike a library's, the archive gets no copy of the register
# save and restore routines or of the stub binding helper: the image it is linked into has its own. The archive is
# defined once the calling directory is fully processed, so that it can take the object libraries of that directory.
function(_darling_ppc_static_library_deferred name)
	get_property(args GLOBAL PROPERTY _DARLING_PPC_STATIC_ARGS_${name})
	cmake_parse_arguments(PPCLIB "" "OUTPUT_NAME"
		"SOURCES;OBJECT_LIBRARIES;COMPILE_DEPENDS;DEFINITIONS;INCLUDE_DIRECTORIES;COMPILE_OPTIONS;DEPENDS"
		${args})
	if (NOT PPCLIB_SOURCES AND NOT PPCLIB_OBJECT_LIBRARIES)
		message(FATAL_ERROR "darling_ppc_static_library(${name}): SOURCES or OBJECT_LIBRARIES is required")
	endif ()
	if (NOT PPCLIB_OUTPUT_NAME)
		set(PPCLIB_OUTPUT_NAME "lib${name}.a")
	endif ()

	set(objects "")
	if (PPCLIB_SOURCES)
		_darling_ppc_compile(objects ${name} "${PPCLIB_SOURCES}"
			"${PPCLIB_DEFINITIONS}" "${PPCLIB_INCLUDE_DIRECTORIES}" "${PPCLIB_COMPILE_OPTIONS}")
	endif ()
	set(objlib_deps "")
	foreach (objlib IN LISTS PPCLIB_OBJECT_LIBRARIES)
		get_property(objlib_objects GLOBAL PROPERTY PPC_OBJECTS_${objlib})
		if (NOT objlib_objects)
			message(FATAL_ERROR "darling_ppc_static_library(${name}): ${objlib} has no ppc objects (not in DARLING_PPC_OBJECT_TARGETS, or in a directory processed later)")
		endif ()
		list(APPEND objects ${objlib_objects})
		list(APPEND objlib_deps ${objlib}_ppc_objects)
	endforeach ()

	_darling_ppc_object_list(object_list ${name} "${objects}")
	set(output "${CMAKE_CURRENT_BINARY_DIR}/ppc/${PPCLIB_OUTPUT_NAME}")
	# q, not r: objects of different directories can have the same name, and r would keep only the last of them
	add_custom_command(OUTPUT "${output}"
		COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/ppc"
		COMMAND "${CMAKE_COMMAND}" -E rm -f "${output}"
		# ar reads no list file: xargs runs it as many times as the arguments need, each appending its part
		COMMAND xargs -d "\\n" -a "${object_list}" "${DARLING_PPC_AR}" qc "${output}"
		COMMAND "${DARLING_PPC_RANLIB}" "${output}"
		DEPENDS ${objects}
		COMMENT "Archiving ppc ${PPCLIB_OUTPUT_NAME}"
		VERBATIM)
	add_custom_target(${name}_ppc DEPENDS "${output}")
	if (objlib_deps OR PPCLIB_DEPENDS)
		add_dependencies(${name}_ppc ${objlib_deps} ${PPCLIB_DEPENDS})
	endif ()
	set_target_properties(${name}_ppc PROPERTIES PPC_FILE "${output}")
	_darling_ppc_track(SLICE_TARGETS ${name}_ppc)
	_darling_ppc_track(COMPILE_TARGETS ${name}_ppc)
endfunction()

function(darling_ppc_static_library name)
	# The arguments are kept as they are, lists included, until the deferred call reads them
	set_property(GLOBAL PROPERTY _DARLING_PPC_STATIC_ARGS_${name} "${ARGN}")
	cmake_language(EVAL CODE "cmake_language(DEFER CALL _darling_ppc_static_library_deferred ${name})")
endfunction()

# darling_ppc_executable(<name>
#     SOURCES <file>...              C, C++ and assembly sources (relative to the calling directory)
#     [COMPILE_DEPENDS <file>...] [DEFINITIONS <-DX>...] [INCLUDE_DIRECTORIES <dir>...] [COMPILE_OPTIONS <opt>...]
#     [LINK_OPTIONS <opt>...]        passed to ld64: the kind of image (-dylinker, -static, -e <symbol>, ...)
#     [STATIC_LIBRARIES <ppc library>...]
#                                    darling_ppc_static_library() archives linked in
#     [LIBRARIES <ppc library>...]   darling_ppc_library() dylibs linked, and loaded at run time, with the libraries they
#                                    re-export (a program that uses libSystem)
#     [START_FILE <object file>]     a darling_ppc_object_file() put first in the link (crt1.10.5, the start file of a program
#                                    that is run by dyld)
#     [LINK_INPUTS <file>...]        further files for the link (archives of the toolchain)
#     [OUTPUT_NAME <file>])          default <name>
#
# Builds ${CMAKE_CURRENT_BINARY_DIR}/ppc/<OUTPUT_NAME>, a thin ppc image, in the target <name>_ppc, for darling_ppc_merge()
# or for installing as it is. Without LIBRARIES it links no dylib (the dynamic linker). It gets its own copy of the
# register save and restore routines and the toolchain's libgcc.
function(darling_ppc_executable name)
	cmake_parse_arguments(PPCEXE "" "OUTPUT_NAME"
		"SOURCES;COMPILE_DEPENDS;DEFINITIONS;INCLUDE_DIRECTORIES;COMPILE_OPTIONS;LINK_OPTIONS;STATIC_LIBRARIES;LIBRARIES;START_FILE;LINK_INPUTS"
		${ARGN})
	if (NOT PPCEXE_SOURCES)
		message(FATAL_ERROR "darling_ppc_executable(${name}): SOURCES is required")
	endif ()
	if (NOT PPCEXE_OUTPUT_NAME)
		set(PPCEXE_OUTPUT_NAME "${name}")
	endif ()

	# _darling_ppc_compile reads the compile dependencies from this name
	set(PPCLIB_COMPILE_DEPENDS ${PPCEXE_COMPILE_DEPENDS})
	_darling_ppc_compile(objects ${name} "${PPCEXE_SOURCES};${DARLING_PPC_PRIVATE_HELPERS}"
		"${PPCEXE_DEFINITIONS}" "${PPCEXE_INCLUDE_DIRECTORIES}" "${PPCEXE_COMPILE_OPTIONS}")

	set(archives "")
	set(archive_deps "")
	foreach (lib IN LISTS PPCEXE_STATIC_LIBRARIES)
		list(APPEND archives "$<TARGET_PROPERTY:${lib}_ppc,PPC_FILE>")
		list(APPEND archive_deps ${lib}_ppc)
	endforeach ()

	# the dylibs, with what they re-export, as darling_ppc_library() links them (ld64 does not find them by install name here)
	set(dylibs "")
	set(dylib_deps "")
	foreach (lib IN LISTS PPCEXE_LIBRARIES)
		_darling_ppc_link_dep(dep ${lib})
		list(APPEND dylibs "$<TARGET_PROPERTY:${lib}_ppc,PPC_FILE>" "$<GENEX_EVAL:$<TARGET_PROPERTY:${lib}_ppc,PPC_REEXPORTED_FILES>>")
		list(APPEND dylib_deps "${dep}" "$<GENEX_EVAL:$<TARGET_PROPERTY:${lib}_ppc,PPC_REEXPORTED_DEPS>>")
		list(APPEND archive_deps ${lib}_ppc)
	endforeach ()
	set(start_file "")
	if (PPCEXE_START_FILE)
		set(start_file "$<TARGET_PROPERTY:${PPCEXE_START_FILE}_ppc,PPC_FILE>")
		list(APPEND archive_deps ${PPCEXE_START_FILE}_ppc)
	endif ()

	_darling_ppc_object_list(object_list ${name} "${objects}")
	set(output "${CMAKE_CURRENT_BINARY_DIR}/ppc/${PPCEXE_OUTPUT_NAME}")
	add_custom_command(OUTPUT "${output}"
		COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/ppc"
		# The SDK that an executable records is what dyld_get_program_sdk_version() reports, and so what the frameworks
		# gate era-specific behavior on (QuickDraw's 256-color screen modes for programs of the 10.5 SDK and earlier). ld64
		# records its own default (10.6) when none is given, so record the deployment target, the SDK these programs are for.
		COMMAND "${DARLING_PPC_LD}" -arch ppc -macosx_version_min ${DARLING_PPC_DEPLOYMENT_TARGET}
			-sdk_version ${DARLING_PPC_DEPLOYMENT_TARGET} ${PPCEXE_LINK_OPTIONS}
			-o "${output}" ${start_file} -filelist "${object_list}" ${archives} ${dylibs} ${PPCEXE_LINK_INPUTS}
			"${DARLING_PPC_LIBGCC}"
		DEPENDS ${objects} "${DARLING_PPC_LD}" ${archives} ${start_file} ${dylib_deps} ${PPCEXE_LINK_INPUTS}
		COMMENT "Linking ppc ${PPCEXE_OUTPUT_NAME}"
		VERBATIM COMMAND_EXPAND_LISTS)
	add_custom_target(${name}_ppc DEPENDS "${output}")
	add_dependencies(${name}_ppc ${APPLE_TARGET_TRIPLET_PRIMARY}-ld ${archive_deps})
	set_target_properties(${name}_ppc PROPERTIES PPC_FILE "${output}")
	_darling_ppc_track(SLICE_TARGETS ${name}_ppc)
	_darling_ppc_track(COMPILE_TARGETS ${name}_ppc)
endfunction()

# darling_ppc_object_file(<name>
#     SOURCES <file>...              C and assembly sources (relative to the calling directory)
#     OUTPUT_NAME <file>             the object file (crt1.10.5.o, ...)
#     [DEFINITIONS <-DX>...] [INCLUDE_DIRECTORIES <dir>...] [COMPILE_OPTIONS <opt>...])
#
# Compiles the sources with the ppc compiler and joins them into one relocatable object file,
# ${CMAKE_CURRENT_BINARY_DIR}/ppc/<OUTPUT_NAME>, in the target <name>_ppc: the start files that the C runtime links
# into every image (Csu's crt1.o and dylib1.o).
function(darling_ppc_object_file name)
	cmake_parse_arguments(PPCOBJ "" "OUTPUT_NAME" "SOURCES;DEFINITIONS;INCLUDE_DIRECTORIES;COMPILE_OPTIONS" ${ARGN})
	if (NOT PPCOBJ_SOURCES OR NOT PPCOBJ_OUTPUT_NAME)
		message(FATAL_ERROR "darling_ppc_object_file(${name}): SOURCES and OUTPUT_NAME are required")
	endif ()
	set(PPCLIB_COMPILE_DEPENDS "")
	_darling_ppc_compile(objects ${name} "${PPCOBJ_SOURCES}"
		"${PPCOBJ_DEFINITIONS}" "${PPCOBJ_INCLUDE_DIRECTORIES}" "${PPCOBJ_COMPILE_OPTIONS}")
	_darling_ppc_object_list(object_list ${name} "${objects}")
	set(output "${CMAKE_CURRENT_BINARY_DIR}/ppc/${PPCOBJ_OUTPUT_NAME}")
	# -keep_private_externs: the symbols the image needs from it (dyld_stub_binding_helper) stay visible to the link
	add_custom_command(OUTPUT "${output}"
		COMMAND "${DARLING_PPC_LD}" -arch ppc -r -keep_private_externs -macosx_version_min ${DARLING_PPC_DEPLOYMENT_TARGET} -o "${output}" -filelist "${object_list}"
		DEPENDS ${objects} "${DARLING_PPC_LD}"
		COMMENT "Linking ppc ${PPCOBJ_OUTPUT_NAME}"
		VERBATIM)
	# part of `all`: the start files of programs are not used by the build itself
	add_custom_target(${name}_ppc ALL DEPENDS "${output}")
	add_dependencies(${name}_ppc ${APPLE_TARGET_TRIPLET_PRIMARY}-ld)
	set_target_properties(${name}_ppc PROPERTIES PPC_FILE "${output}")
	_darling_ppc_track(SLICE_TARGETS ${name}_ppc)
	_darling_ppc_track(COMPILE_TARGETS ${name}_ppc)
endfunction()

# darling_ppc_prebuilt_library(<name> <file in the toolchain's target lib directory> INSTALL_NAME <path>
#                              [CHANGE <old> <new>]...)
#
# A ppc dylib that the toolchain ships ready built (the GCC runtime libraries), with its install name
# and the paths of its dependencies pointed at the system's. The result is the PPC_FILE of <name>_ppc,
# for darling_ppc_merge() like a library built here.
function(darling_ppc_prebuilt_library name file)
	cmake_parse_arguments(PREBUILT "" "INSTALL_NAME" "CHANGE" ${ARGN})
	set(source "${DARLING_PPC_TOOLCHAIN}/${DARLING_PPC_TRIPLE}/lib/${file}")
	set(output "${CMAKE_CURRENT_BINARY_DIR}/ppc/prebuilt/${file}")
	set(changes "")
	set(rest ${PREBUILT_CHANGE})
	while (rest)
		list(POP_FRONT rest old new)
		list(APPEND changes COMMAND "${DARLING_PPC_TOOLCHAIN}/bin/${DARLING_PPC_TRIPLE}-install_name_tool" -change "${old}" "${new}" "${output}")
	endwhile ()
	add_custom_command(OUTPUT "${output}"
		COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/ppc/prebuilt"
		COMMAND "${CMAKE_COMMAND}" -E copy "${source}" "${output}"
		COMMAND "${DARLING_PPC_TOOLCHAIN}/bin/${DARLING_PPC_TRIPLE}-install_name_tool" -id "${PREBUILT_INSTALL_NAME}" "${output}"
		${changes}
		DEPENDS "${source}"
		COMMENT "Preparing the ppc ${file}"
		VERBATIM)
	add_custom_target(${name}_ppc DEPENDS "${output}")
	set_target_properties(${name}_ppc PROPERTIES PPC_FILE "${output}" PPC_INSTALL_NAME "${PREBUILT_INSTALL_NAME}")
	_darling_ppc_track(SLICE_TARGETS ${name}_ppc)
endfunction()

# darling_ppc_mirror(<target> <source dir> <destination dir> [BYPRODUCTS <file>...])
#
# Copies a tree of Objective-C headers and sources to the destination with the clang-only annotations
# that GCC cannot parse removed (nullability, lightweight generics, __kindof; cmake/ppc/sanitize-objc.py).
# The sources of such a tree are compiled from the copy, and its headers are found there first. The
# files that are compiled are named in BYPRODUCTS, so that their compiles wait for the copy.
#
# Every copy is an output of the command, and the script rewrites only the ones that change, so that
# a compile is redone when the copy of its source or of a header it includes changes. The stamp only
# orders the compiles after the first copy: it is written once, because every compile depends on it.
function(darling_ppc_mirror target src dst)
	cmake_parse_arguments(MIRROR "" "" "BYPRODUCTS" ${ARGN})
	# the suffixes that sanitize-objc.py copies (SUFFIXES there)
	set(patterns "")
	foreach (suffix IN ITEMS h m mm c S s inc def gperf)
		list(APPEND patterns "${src}/*.${suffix}")
	endforeach ()
	file(GLOB_RECURSE inputs CONFIGURE_DEPENDS ${patterns})
	list(FILTER inputs EXCLUDE REGEX "/(submodules|Examples|tests?)/")
	set(copies ${MIRROR_BYPRODUCTS})
	foreach (input IN LISTS inputs)
		# a link whose target is absent is not copied
		if (EXISTS "${input}")
			file(RELATIVE_PATH relative "${src}" "${input}")
			list(APPEND copies "${dst}/${relative}")
		endif ()
	endforeach ()
	list(REMOVE_DUPLICATES copies)
	set(stamp "${dst}.stamp")
	add_custom_command(OUTPUT "${stamp}" BYPRODUCTS ${copies}
		COMMAND python3 "${CMAKE_SOURCE_DIR}/cmake/ppc/sanitize-objc.py" "${src}" "${dst}"
		COMMAND sh -c "test -e \"$0\" || : > \"$0\"" "${stamp}"
		DEPENDS ${inputs} "${CMAKE_SOURCE_DIR}/cmake/ppc/sanitize-objc.py"
		COMMENT "Preparing the ppc copy of ${src}"
		VERBATIM)
	foreach (file IN LISTS MIRROR_BYPRODUCTS)
		set_source_files_properties("${file}" PROPERTIES GENERATED TRUE)
	endforeach ()
	add_custom_target(${target} DEPENDS "${stamp}")
	set_property(GLOBAL APPEND PROPERTY DARLING_PPC_MIRRORS "${dst}|${src}")
endfunction()

# darling_ppc_object_library(<object library target>)
#
# Compiles the sources of an existing OBJECT library target with the ppc compiler, with the compile
# flags the calling directory has (-D, -I, -include, -std= of CMAKE_C_FLAGS), once the directory is
# fully processed (per-file flags set after the library was created are honoured). The object files
# are recorded under the name of the library (global property PPC_OBJECTS_<name>) for
# darling_ppc_library(... OBJECT_LIBRARIES <name>...). add_darling_object_library() calls this for
# the libraries listed in DARLING_PPC_OBJECT_TARGETS. DARLING_PPC_OBJECT_OPTIONS are further options
# for all of them (the directory's own -D options that add_definitions() keeps out of its properties).
function(_darling_ppc_object_library_deferred name)
	# The calling directory can replace the sources (PPC_OBJECT_SOURCES_<name>) or leave some out
	# (PPC_OBJECT_EXCLUDE_<name>, for those that need Blocks, dispatch or another service the
	# ppc slice does not have), or add some (PPC_OBJECT_EXTRA_SOURCES_<name>)
	if (DEFINED PPC_OBJECT_SOURCES_${name})
		set(sources ${PPC_OBJECT_SOURCES_${name}})
	else ()
		get_target_property(sources ${name} SOURCES)
	endif ()
	if (PPC_OBJECT_EXCLUDE_${name})
		list(REMOVE_ITEM sources ${PPC_OBJECT_EXCLUDE_${name}})
	endif ()
	list(APPEND sources ${PPC_OBJECT_EXTRA_SOURCES_${name}})
	list(REMOVE_DUPLICATES sources)
	set(options "")
	separate_arguments(c_flags UNIX_COMMAND "${CMAKE_C_FLAGS}")
	set(take_next FALSE)
	foreach (flag IN LISTS c_flags)
		if (take_next)
			list(APPEND options "${flag}")
			set(take_next FALSE)
		elseif (flag STREQUAL "-include")
			list(APPEND options "${flag}")
			set(take_next TRUE)
		elseif (flag MATCHES "^(-D|-I|-std=)")
			list(APPEND options "${flag}")
		endif ()
	endforeach ()
	list(APPEND options ${DARLING_PPC_OBJECT_OPTIONS} ${PPC_OBJECT_OPTIONS_${name}})
	# The variants (cancelable, extsn, ...) are the same sources with other definitions on the target
	get_target_property(target_flags ${name} COMPILE_FLAGS)
	if (target_flags)
		_darling_ppc_filter_flags(target_flags "${target_flags}")
		list(APPEND options ${target_flags})
	endif ()
	get_target_property(target_defs ${name} COMPILE_DEFINITIONS)
	foreach (def IN LISTS target_defs)
		if (def)
			list(APPEND options "-D${def}")
		endif ()
	endforeach ()
	_darling_ppc_compile(objects ${name} "${sources}" "" "" "${options}")
	set_property(GLOBAL PROPERTY PPC_OBJECTS_${name} "${objects}")
	add_custom_target(${name}_ppc_objects DEPENDS ${objects})
	_darling_ppc_track(COMPILE_TARGETS ${name}_ppc_objects)
endfunction()

function(darling_ppc_object_library name)
	# The arguments of a deferred call are evaluated when it runs, by when this function's variables are gone
	cmake_language(EVAL CODE "cmake_language(DEFER CALL _darling_ppc_object_library_deferred ${name})")
endfunction()

# darling_ppc_merge(<clang target> <ppc library>)
#
# After <clang target> is linked (and signed), puts the ppc slice of <ppc library> into the fat
# file it produced, replacing an older ppc slice. Redone when either side is rebuilt. Part of `all`.
#
# A link writes the fat file anew, without the ppc slice. For that the link itself also ends with
# the merge, so that building <clang target> alone leaves a complete file
# (darling_ppc_merge_after_link()); <ppc library> is built before it. The merge step of its own
# stays for a ppc library that changes while <clang target> is not linked again.
function(darling_ppc_merge target ppc_name)
	set(ppc_file "$<TARGET_PROPERTY:${ppc_name}_ppc,PPC_FILE>")
	set(fat "$<TARGET_FILE:${target}>")
	set(stamp "${CMAKE_CURRENT_BINARY_DIR}/ppc/${target}.merge-stamp")
	add_custom_command(OUTPUT "${stamp}"
		COMMAND "${CMAKE_COMMAND}" -DLIPO=${DARLING_PPC_LIPO} "-DFAT=${fat}" -DPPC=${ppc_file}
			-P "${DARLING_PPC_MERGE_SCRIPT}"
		COMMAND "${CMAKE_COMMAND}" -E touch "${stamp}"
		DEPENDS ${target} ${ppc_name}_ppc "${ppc_file}" "${DARLING_PPC_MERGE_SCRIPT}"
		COMMENT "Adding the ppc slice to $<TARGET_FILE_NAME:${target}>"
		VERBATIM)
	add_custom_target(${target}_ppc_merge ALL DEPENDS "${stamp}")
	_darling_ppc_track(MERGE_TARGETS ${target}_ppc_merge)
	_darling_ppc_track(MANIFEST_ENTRIES
		"${fat}|${ppc_file}|$<TARGET_PROPERTY:${ppc_name}_ppc,PPC_INSTALL_NAME>")
	# deferred to the end of the directory, so that the merge comes after every other step that the
	# directory adds to the link (the arguments of a deferred call are evaluated when it runs)
	cmake_language(EVAL CODE "cmake_language(DEFER CALL darling_ppc_merge_after_link ${target} ${ppc_name})")
endfunction()

# darling_ppc_merge_after_link(<clang target> <ppc library>)
#
# Ends what writes the fat file of <clang target> with the merge of its ppc slice: its link, or the
# lipo step of a framework with one library per architecture (darling_lipo()). CMake adds such a step
# only in the directory of the target, so where darling_ppc_merge() is called from another one, this
# is called in the target's directory too; darling_ppc_merge() itself does nothing of the kind there.
# Does nothing for a file that no step of this directory writes.
function(darling_ppc_merge_after_link target ppc_name)
	if (NOT TARGET ${target})
		return()
	endif ()
	get_target_property(aliased ${target} ALIASED_TARGET)
	if (aliased)
		set(target ${aliased})
	endif ()
	get_target_property(dir ${target} SOURCE_DIR)
	if (NOT dir STREQUAL CMAKE_CURRENT_SOURCE_DIR)
		return()
	endif ()
	set(merge "${CMAKE_COMMAND}" -DLIPO=${DARLING_PPC_LIPO}
		"-DPPC=$<TARGET_PROPERTY:${ppc_name}_ppc,PPC_FILE>")
	get_target_property(imported ${target} IMPORTED)
	get_target_property(type ${target} TYPE)
	if (imported)
		if (NOT TARGET ${target}_lipo)
			return()
		endif ()
		get_target_property(fat ${target} IMPORTED_LOCATION)
		add_dependencies(${target}_lipo ${ppc_name}_ppc)
		add_custom_command(OUTPUT "${fat}.lipo-stamp" APPEND
			COMMAND ${merge} "-DFAT=${fat}" -P "${DARLING_PPC_MERGE_SCRIPT}")
	elseif (type MATCHES "^(SHARED_LIBRARY|MODULE_LIBRARY|EXECUTABLE)$")
		add_dependencies(${target} ${ppc_name}_ppc)
		add_custom_command(TARGET ${target} POST_BUILD
			COMMAND ${merge} "-DFAT=$<TARGET_FILE:${target}>" -P "${DARLING_PPC_MERGE_SCRIPT}"
			VERBATIM)
	endif ()
endfunction()

# darling_ppc_framework(<name>
#     [PARENT <umbrella>]            the umbrella framework it is under (add_framework()'s PARENT)
#     SOURCES <file>...              relative to the calling directory
#     [LIBRARIES <ppc library>...]   besides libSystem
#     [INCLUDE_DIRECTORIES <dir>...] [COMPILE_OPTIONS <opt>...])
#
# The ppc slice of a framework that add_framework() builds: a darling_ppc_library() with the framework's install name
# (in the umbrella's Frameworks directory with PARENT), the DYLIB_COMPAT_VERSION and DYLIB_CURRENT_VERSION of the
# calling directory, and CoreFoundation's ppc headers, merged into the framework's fat file.
function(darling_ppc_framework name)
	cmake_parse_arguments(PPCFW "" "PARENT" "SOURCES;LIBRARIES;INCLUDE_DIRECTORIES;COMPILE_OPTIONS" ${ARGN})
	if (PPCFW_PARENT)
		set(install_name
			"/System/Library/Frameworks/${PPCFW_PARENT}.framework/Versions/A/Frameworks/${name}.framework/Versions/A/${name}")
	else ()
		set(install_name "/System/Library/Frameworks/${name}.framework/Versions/A/${name}")
	endif ()
	set(versions "")
	if (DYLIB_COMPAT_VERSION)
		list(APPEND versions COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION})
	endif ()
	if (DYLIB_CURRENT_VERSION)
		list(APPEND versions CURRENT_VERSION ${DYLIB_CURRENT_VERSION})
	endif ()
	set(cf "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	darling_ppc_library(${name}
		SOURCES ${PPCFW_SOURCES}
		COMPILE_DEPENDS "${cf}/corefoundation.stamp"
		INCLUDE_DIRECTORIES ${PPCFW_INCLUDE_DIRECTORIES} "${cf}/corefoundation" "${cf}/corefoundation/include"
		COMPILE_OPTIONS -fconstant-cfstrings ${PPCFW_COMPILE_OPTIONS}
		OUTPUT_NAME ${name}
		INSTALL_NAME "${install_name}"
		${versions}
		LIBRARIES system ${PPCFW_LIBRARIES}
		STATIC_LIBGCC)
	add_dependencies(${name}_ppc cf_ppc_mirror)
	darling_ppc_merge(${name} ${name})
endfunction()

# darling_ppc_objc_framework(<name>
#     [SOURCES <file>...]            relative to the calling directory; default: the sources of the target <name>
#     [EXCLUDE <regex>]              leaves out the sources that match
#     [LIBRARIES <ppc library>...]   besides system, objc, CoreFoundation and Foundation
#     [VERSION <letter>]             the framework version in the install name; default A
#     [INCLUDE_DIRECTORIES <dir>...] [COMPILE_OPTIONS <opt>...])
#
# The ppc slice of an Objective-C framework that add_framework() builds, with the versions of the calling directory. It is
# compiled from a copy of the directory that GCC can parse (darling_ppc_mirror()), against the copies of the headers of
# Foundation, AppKit and what AppKit's headers include.
function(darling_ppc_objc_framework name)
	cmake_parse_arguments(PPCFW "" "VERSION;EXCLUDE" "SOURCES;LIBRARIES;INCLUDE_DIRECTORIES;COMPILE_OPTIONS" ${ARGN})
	if (NOT PPCFW_VERSION)
		set(PPCFW_VERSION A)
	endif ()
	if (NOT PPCFW_SOURCES)
		get_target_property(PPCFW_SOURCES ${name} SOURCES)
	endif ()
	if (PPCFW_EXCLUDE)
		list(FILTER PPCFW_SOURCES EXCLUDE REGEX "${PPCFW_EXCLUDE}")
	endif ()

	set(cocotron "${CMAKE_BINARY_DIR}/src/external/cocotron")
	set(cf "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(foundation "${CMAKE_BINARY_DIR}/src/external/foundation/ppc-mirror/foundation")
	set(uifoundation "${CMAKE_BINARY_DIR}/src/private-frameworks/UIFoundation/ppc-mirror/uifoundation")
	set(stamps "${cocotron}/AppKit/ppc-mirror/cocotron.stamp" "${uifoundation}.stamp"
		"${cocotron}/AppKit/ppc-mirror/coreimage-include.stamp" "${cocotron}/AppKit/ppc-mirror/corevideo-include.stamp"
		"${cf}/corefoundation.stamp" "${foundation}.stamp")
	set(includes "${cocotron}/AppKit/ppc-mirror/cocotron/Cocoa/include" "${cocotron}/AppKit/ppc-mirror/cocotron/AppKit/include"
		"${uifoundation}/include"
		"${cocotron}/AppKit/ppc-mirror/coreimage-include" "${cocotron}/AppKit/ppc-mirror/corevideo-include")
	foreach (framework IN ITEMS QuartzCore CoreData CoreText CoreGraphics Onyx2D)
		string(TOLOWER "${framework}" lower)
		list(APPEND stamps "${cocotron}/${framework}/ppc-mirror/${lower}.stamp")
		list(APPEND includes "${cocotron}/${framework}/ppc-mirror/${lower}/include")
	endforeach ()
	list(APPEND includes "${cf}/corefoundation" "${cf}/corefoundation/include"
		"${foundation}/include" "${foundation}/include/Foundation")

	string(TOLOWER "${name}" lower)
	set(mirror "${CMAKE_CURRENT_BINARY_DIR}/ppc-mirror/${lower}")
	list(TRANSFORM PPCFW_SOURCES PREPEND "${mirror}/")
	darling_ppc_mirror(${lower}_ppc_mirror_target "${CMAKE_CURRENT_SOURCE_DIR}" "${mirror}" BYPRODUCTS ${PPCFW_SOURCES})
	darling_ppc_library(${name}
		SOURCES ${PPCFW_SOURCES}
		COMPILE_DEPENDS "${mirror}.stamp" ${stamps}
		DEFINITIONS -DDEPLOYMENT_TARGET_MACOSX=1 -D__CONSTANT_CFSTRINGS__=1 -D__CONSTANT_STRINGS__=1
			-DOBJC_OLD_DISPATCH_PROTOTYPES=1
		INCLUDE_DIRECTORIES ${PPCFW_INCLUDE_DIRECTORIES} "${mirror}/include" "${mirror}/src" ${includes}
		COMPILE_OPTIONS -fnext-runtime -fobjc-exceptions -fconstant-cfstrings ${PPCFW_COMPILE_OPTIONS}
		OUTPUT_NAME ${name}
		INSTALL_NAME "/System/Library/Frameworks/${name}.framework/Versions/${PPCFW_VERSION}/${name}"
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		LIBRARIES system objc CoreFoundation Foundation ${PPCFW_LIBRARIES}
		STATIC_LIBGCC)
	add_dependencies(${name}_ppc ${lower}_ppc_mirror_target appkit_ppc_mirror_target appkit_ci_ppc_mirror_target
		appkit_cv_ppc_mirror_target uifoundation_ppc_mirror_target quartzcore_ppc_mirror_target coredata_ppc_mirror_target
		coretext_ppc_mirror_target coregraphics_ppc_mirror_target onyx2d_ppc_mirror_target cf_ppc_mirror
		foundation_ppc_mirror_target)
	darling_ppc_merge(${name} ${name})
endfunction()

# The headers the ppc compiles read that the build generates: the MIG interfaces of Mach (libsyscall) and of
# asl, which the SDK's usr/include has symlinks to (create_symlink() in xnu/libsyscall and syslog). The clang
# slices get them from the order the units are built in; a build of the ppc slices alone has no such order, so
# every target that compiles waits for these.
set(DARLING_PPC_HEADER_GENERATORS
	libsyscall_generate_mig_headers libsyscall_generate_mig_internal_headers syslog_generate_mig_headers)

# Defines ppc-slices and ppc-slices-merged once every directory has defined its libraries, and orders the compiles
# after the generated headers.
#
#   ppc-slices          every <name>_ppc: the thin slices, which need ld64 and the ppc toolchain, and none of the
#                       clang slices (beyond the tools and headers they use)
#   ppc-slices-merged   every <name>_ppc_merge: the slices added to the fat files, with the clang slices they go in
#
# It also writes ppc-slices.manifest to the build directory, a line "<fat file>|<ppc file>|<install name>" for each
# merge, which tests/ppc-slice.cmake reads in THIN mode to find the thin files of a build of ppc-slices.
function(_darling_ppc_finalize)
	# the Linux part alone defines no ppc slice (src/CMakeLists.txt returns before the Mach-O part)
	if (NOT DARLING_BUILD_MACHO)
		return()
	endif ()
	get_property(slices GLOBAL PROPERTY DARLING_PPC_SLICE_TARGETS)
	get_property(compiling GLOBAL PROPERTY DARLING_PPC_COMPILE_TARGETS)
	get_property(merges GLOBAL PROPERTY DARLING_PPC_MERGE_TARGETS)
	# a build that takes units from another job (DARLING_SKIP_UNITS) has the libraries of those units there
	if (NOT slices OR NOT merges)
		if (DARLING_SKIP_UNITS AND NOT slices AND NOT merges)
			return()
		endif ()
		message(FATAL_ERROR "DARLING_PPC is ON but the build defines no ppc slice to merge "
			"(slices: '${slices}', merges: '${merges}')")
	endif ()
	# the generators are in the core unit, which a build may take from another job
	set(generators "")
	foreach (generator IN LISTS DARLING_PPC_HEADER_GENERATORS)
		if (TARGET ${generator})
			list(APPEND generators ${generator})
		elseif (NOT "core" IN_LIST DARLING_SKIP_UNITS)
			message(FATAL_ERROR "ppc slice: the target ${generator}, which generates headers the ppc compiles read, is not defined")
		endif ()
	endforeach ()
	# the targets of the directories with plain mig() headers (_darling_ppc_compile): they wait for the generators above,
	# and the compiles wait for them
	get_property(registered GLOBAL PROPERTY DARLING_PPC_GENERATOR_TARGETS)
	foreach (generator IN LISTS registered)
		if (NOT TARGET ${generator})
			message(FATAL_ERROR "ppc slice: the registered generator target ${generator} is not defined")
		endif ()
		if (generators)
			add_dependencies(${generator} ${generators})
		endif ()
	endforeach ()
	list(APPEND generators ${registered})
	if (generators)
		foreach (target IN LISTS compiling)
			add_dependencies(${target} ${generators})
		endforeach ()
	endif ()
	add_custom_target(ppc-slices COMMENT "The ppc slices")
	add_dependencies(ppc-slices ${slices})
	add_custom_target(ppc-slices-merged COMMENT "The ppc slices, in the fat files")
	add_dependencies(ppc-slices-merged ${merges})
	get_property(manifest GLOBAL PROPERTY DARLING_PPC_MANIFEST_ENTRIES)
	list(JOIN manifest "\n" manifest)
	file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/ppc-slices.manifest" CONTENT "${manifest}\n")
	# the sources of all ppc compiles, for the ctest ppc_nonascii_literals; those compiled from a copy
	# (darling_ppc_mirror) are named by their originals
	get_property(ppc_sources GLOBAL PROPERTY DARLING_PPC_SOURCES)
	get_property(mirrors GLOBAL PROPERTY DARLING_PPC_MIRRORS)
	set(source_list "")
	foreach (source IN LISTS ppc_sources)
		foreach (mirror IN LISTS mirrors)
			string(REPLACE "|" ";" mirror "${mirror}")
			list(GET mirror 0 mirror_dst)
			list(GET mirror 1 mirror_src)
			string(LENGTH "${mirror_dst}/" dst_length)
			string(SUBSTRING "${source}" 0 ${dst_length} source_head)
			if (source_head STREQUAL "${mirror_dst}/")
				string(SUBSTRING "${source}" ${dst_length} -1 source_tail)
				set(source "${mirror_src}/${source_tail}")
				break()
			endif ()
		endforeach ()
		list(APPEND source_list "${source}")
	endforeach ()
	list(REMOVE_DUPLICATES source_list)
	list(JOIN source_list "\n" source_list)
	file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/ppc-sources.txt" CONTENT "${source_list}\n")
	list(LENGTH slices slice_count)
	list(LENGTH merges merge_count)
	string(REPLACE ";" " " slice_list "${slices}")
	string(REPLACE ";" " " merge_list "${merges}")
	message(STATUS "ppc-slices: ${slice_count} targets: ${slice_list}")
	message(STATUS "ppc-slices-merged: ${merge_count} targets: ${merge_list}")
endfunction()

cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL _darling_ppc_finalize)

cmake_policy(POP)

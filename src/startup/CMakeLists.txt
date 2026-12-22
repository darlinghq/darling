project(dyld-bin)

cmake_minimum_required(VERSION 3.13)

if(COMMAND cmake_policy)
	cmake_policy(SET CMP0003 NEW)
	cmake_policy(SET CMP0005 NEW)
endif(COMMAND cmake_policy)

enable_language(C ASM)

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -std=gnu11 -ggdb")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++11")
#set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,-Ttext-segment,0x400000 -Wl,-Tbss,0x410000 -Wl,-Tdata,0x420000")
add_definitions(-DINSTALL_PREFIX="${CMAKE_INSTALL_PREFIX}" -D_GNU_SOURCE -DMLDR_BUILD)

# Android builds link the guest's /private/tmp to the host's temporary directory when the launcher
# starts (TMPDIR, or DARLING_ANDROID_TMPDIR given at build time)
if (DARLING_ANDROID_HOST)
	add_definitions(-DDARLING_ANDROID_HOST=1 -DDARLING_ANDROID_TMPDIR="${DARLING_ANDROID_TMPDIR}")
endif()

# The emulation layer (mldr/emu/): the Mach-O architectures mldr runs through an emulator backend on
# this host, besides the host's own. On aarch64 hosts the guests are x86_64 and i386, and the
# backend is a library mldr loads at run time (FEX's libdarling-fexcore.so). On x86_64 hosts the
# guest is i386, run natively in the processor's compatibility mode inside the 64-bit mldr
# (mldr/emu/emu_compat32.h); a kernel that runs no 32-bit code runs no i386 programs. Adding ppc to the list
# runs 32-bit PowerPC programs with the PowerPC backend (mldr/emu/ppc/emu_ppc.h).
# Other guest architectures (and these, when left out of the list) can be run by the external
# emulator backend instead, which is configured at run time (mldr/emu/emu_external.h).
option(WITH_DYNARMIC "Build the Dynarmic backend for ARM64 guests on x86_64 hosts" OFF)

if (NOT DEFINED DARLING_EMU_GUESTS)
	if (CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
		set(DARLING_EMU_GUESTS x86_64 i386)
	elseif (CMAKE_SYSTEM_PROCESSOR MATCHES "x86[-_]64|AMD64|amd64")
		set(DARLING_EMU_GUESTS i386)
	else()
		set(DARLING_EMU_GUESTS "")
	endif()
endif()
if (WITH_DYNARMIC)
	if (NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86[-_]64|AMD64|amd64)$")
		message(FATAL_ERROR "WITH_DYNARMIC needs an x86_64 host")
	endif()
	list(APPEND DARLING_EMU_GUESTS arm64)
	list(REMOVE_DUPLICATES DARLING_EMU_GUESTS)
endif()
set(DARLING_EMU_COMPAT32 OFF)
set(DARLING_EMU_PPC OFF)
set(DARLING_EMU_BACKEND_LIB "libdarling-fexcore.so" CACHE STRING
	"File name of the emulator backend library mldr loads for guest architectures")
set(DARLING_EMU_BACKEND_PAGE_SIZE 4096 CACHE STRING
	"Page size the emulator backend's guests need; larger-page hosts run them in muvm")

set(DARLING_EMU_DEFINITIONS "")
if (DARLING_EMU_GUESTS)
	if (CMAKE_SYSTEM_PROCESSOR MATCHES "x86[-_]64|AMD64|amd64")
		set(x86_64_host_guests ${DARLING_EMU_GUESTS})
		list(REMOVE_ITEM x86_64_host_guests ppc arm64)
		if (NOT x86_64_host_guests STREQUAL "i386")
			message(FATAL_ERROR "DARLING_EMU_GUESTS: x86_64 hosts run i386 guests and optionally ppc and arm64 guests")
		endif()
		set(DARLING_EMU_COMPAT32 ON)
		list(APPEND DARLING_EMU_DEFINITIONS DARLING_EMU_COMPAT32=1)
	elseif (NOT CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
		message(FATAL_ERROR "DARLING_EMU_GUESTS: the emulation layer's host side is implemented for aarch64 and x86_64 hosts only")
	endif()
	list(APPEND DARLING_EMU_DEFINITIONS DARLING_EMU=1
		DARLING_EMU_BACKEND_LIB="${DARLING_EMU_BACKEND_LIB}"
		DARLING_EMU_BACKEND_PAGE_SIZE=${DARLING_EMU_BACKEND_PAGE_SIZE})
	foreach (guest IN LISTS DARLING_EMU_GUESTS)
		if (guest STREQUAL "x86_64")
			list(APPEND DARLING_EMU_DEFINITIONS DARLING_EMU_GUEST_X86_64=1)
		elseif (guest STREQUAL "i386")
			list(APPEND DARLING_EMU_DEFINITIONS DARLING_EMU_GUEST_I386=1)
		elseif (guest STREQUAL "arm64")
			if (NOT WITH_DYNARMIC)
				message(FATAL_ERROR "DARLING_EMU_GUESTS arm64 needs -DWITH_DYNARMIC=ON")
			endif()
			list(APPEND DARLING_EMU_DEFINITIONS DARLING_EMU_GUEST_ARM64=1)
		elseif (guest STREQUAL "ppc")
			list(APPEND DARLING_EMU_DEFINITIONS DARLING_EMU_GUEST_PPC=1)
			set(DARLING_EMU_PPC ON)
		else()
			message(FATAL_ERROR "DARLING_EMU_GUESTS: unknown guest architecture ${guest}")
		endif()
	endforeach()
endif()

add_executable(darling darling.c launcher-env.c launcher-hostlink.c launcher-ids.c launcher-locale.c launcher-marker.c launcher-mode.c launcher-openargs.c launcher-prefix.c launcher-pulse.c launcher-server.c launcher-splitcache.c launcher-status.c launcher-timezone.c launcher-tmp.c launcher-path.c launcher-workdir.c muvm-trampoline.c)
# The launcher hands emulated programs to muvm on hosts whose pages are too large for the backend; the
# compatibility-mode backend runs on the host's own pages and needs none of it.
if (NOT DARLING_EMU_COMPAT32)
	target_compile_definitions(darling PRIVATE ${DARLING_EMU_DEFINITIONS})
endif()

# Bionic has forkpty() and openpty() in libc and no libutil
if (NOT DARLING_ANDROID_HOST)
	target_link_libraries(darling -lutil)
endif()

include_directories(${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_BINARY_DIR}/src/external/darlingserver/include ${CMAKE_SOURCE_DIR}/src/external/darlingserver/include)

# an unprivileged launcher finds its installation prefix from <prefix>/<bindir>/darling
file(RELATIVE_PATH darling_launcher_bindir "${CMAKE_INSTALL_PREFIX}" "${CMAKE_INSTALL_FULL_BINDIR}")
target_compile_definitions(darling PRIVATE LAUNCHER_BINDIR=\"${darling_launcher_bindir}\")
install(TARGETS darling DESTINATION ${CMAKE_INSTALL_BINDIR}
    PERMISSIONS
    OWNER_READ OWNER_WRITE OWNER_EXECUTE
    GROUP_READ GROUP_EXECUTE
    WORLD_READ WORLD_EXECUTE
    SETUID)

# Optional binfmt_misc handler for Mach-O files on the host. It is installed outside lib/binfmt.d so
# that distributions which scan that directory do not enable it without the administrator's consent.
add_executable(darling-binfmt binfmt/darling-binfmt.c)
target_compile_definitions(darling-binfmt PRIVATE HOST_LAUNCHER=\"${CMAKE_INSTALL_FULL_BINDIR}/darling\")
install(TARGETS darling-binfmt DESTINATION libexec/darling/bin)
configure_file(binfmt/darling-host.conf.in ${CMAKE_CURRENT_BINARY_DIR}/darling.conf @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/darling.conf DESTINATION share/darling/binfmt)

# The same helper compiled against stand-in launcher and mldr paths, to check the argv it builds in
# both the host and guest cases without needing an installed Darling.
add_executable(darling-binfmt-test binfmt/darling-binfmt.c)
add_executable(darling-binfmt-stub ${CMAKE_SOURCE_DIR}/tests/binfmt-stub.c)
set(Darling_binfmt_test_dir ${CMAKE_CURRENT_BINARY_DIR}/binfmt-test)
target_compile_definitions(darling-binfmt-test PRIVATE
	HOST_LAUNCHER=\"${Darling_binfmt_test_dir}/launcher\"
	GUEST_MLDR=\"${Darling_binfmt_test_dir}/mldr\")

# host build of darpath; the Darling build is in src/tools
add_executable(darpath_host ${CMAKE_SOURCE_DIR}/src/tools/darpath.c ${CMAKE_SOURCE_DIR}/src/tools/darpath-map.c)
set_target_properties(darpath_host PROPERTIES OUTPUT_NAME darpath)
install(TARGETS darpath_host DESTINATION ${CMAKE_INSTALL_BINDIR})

# The prefix mappings darpath makes (--map/--unmap/--maps) are ordinary symbolic links in the prefix
add_executable(darpath_map_test ${CMAKE_SOURCE_DIR}/tests/darpath/map.c ${CMAKE_SOURCE_DIR}/src/tools/darpath-map.c)
target_include_directories(darpath_map_test PRIVATE ${CMAKE_SOURCE_DIR}/src/tools)
add_test(NAME darpath_map COMMAND darpath_map_test)

if (DARLING_CROSS_BUILD)
	# rtsig cannot run when it is built for the target, so use the copy built
	# for the build machine. The RT signal range is set by the C library
	# (glibc reserves the first two for itself), which is assumed to be the
	# same kind on both machines; set LINUX_SIGRTMIN/LINUX_SIGRTMAX to the
	# target's values when it is not.
	if (DEFINED LINUX_SIGRTMIN AND DEFINED LINUX_SIGRTMAX)
		darling_write_if_different("${CMAKE_CURRENT_BINARY_DIR}/rtsig.h"
			"#define LINUX_SIGRTMIN ${LINUX_SIGRTMIN}\n#define LINUX_SIGRTMAX ${LINUX_SIGRTMAX}\n")
	else()
		# written next to it first, so that an unchanged rtsig.h keeps its timestamp and its includers stay built
		execute_process(COMMAND "${DARLING_HOST_RTSIG}" "${CMAKE_CURRENT_BINARY_DIR}/rtsig.h.new"
			RESULT_VARIABLE rtsig_res)
		if (NOT rtsig_res EQUAL 0)
			message(FATAL_ERROR "Cannot determine the RT signal range; set LINUX_SIGRTMIN and LINUX_SIGRTMAX")
		endif()
		execute_process(COMMAND ${CMAKE_COMMAND} -E copy_if_different
			"${CMAKE_CURRENT_BINARY_DIR}/rtsig.h.new" "${CMAKE_CURRENT_BINARY_DIR}/rtsig.h")
	endif()
	add_custom_target(rtsig_h)
else()
	add_executable(rtsig rtsig.c)
	add_custom_command(OUTPUT rtsig.h DEPENDS rtsig COMMAND ${CMAKE_CURRENT_BINARY_DIR}/rtsig rtsig.h COMMENT "Determining available RT signals")
	add_custom_target(rtsig_h DEPENDS rtsig.h)
endif()

# shellspawn runs inside the prefix (src/shellspawn); its descriptor helpers
# are plain POSIX and are tested on the host
add_executable(shellspawn_fds_test ${CMAKE_SOURCE_DIR}/tests/shellspawn/fds.c)
target_include_directories(shellspawn_fds_test PRIVATE ${CMAKE_SOURCE_DIR}/src/shellspawn)
add_test(NAME shellspawn_fds COMMAND shellspawn_fds_test)

# the choice of the shell shellspawn starts for the user
add_executable(shellspawn_shell_test ${CMAKE_SOURCE_DIR}/tests/shellspawn/shell.c)
target_include_directories(shellspawn_shell_test PRIVATE ${CMAKE_SOURCE_DIR}/src/shellspawn)
add_test(NAME shellspawn_shell COMMAND shellspawn_shell_test)

# the local directory node (src/frameworks/OpenDirectory/CFOpenDirectory) stores
# account changes with this plain C helper
add_executable(od_passwd_file_test
	${CMAKE_SOURCE_DIR}/tests/opendirectory/passwd-file.c
	${CMAKE_SOURCE_DIR}/src/frameworks/OpenDirectory/CFOpenDirectory/src/od_passwd_file.c)
target_include_directories(od_passwd_file_test PRIVATE
	${CMAKE_SOURCE_DIR}/src/frameworks/OpenDirectory/CFOpenDirectory/src)
add_test(NAME od_passwd_file COMMAND od_passwd_file_test)

# the setuid launcher's id switching; the test supplies its own id system calls
add_executable(launcher_ids_test ${CMAKE_SOURCE_DIR}/tests/launcher/ids.c launcher-ids.c)
target_include_directories(launcher_ids_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME launcher_ids COMMAND launcher_ids_test)

# what the setuid launcher passes to darlingserver
add_executable(launcher_env_test ${CMAKE_SOURCE_DIR}/tests/launcher/env.c launcher-env.c)
target_include_directories(launcher_env_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME launcher_env COMMAND launcher_env_test)

# the locale a new prefix gets from the host's locale environment, and how it is written to the prefix
add_executable(launcher_locale_test ${CMAKE_SOURCE_DIR}/tests/launcher/locale.c launcher-locale.c)
target_include_directories(launcher_locale_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME launcher_locale COMMAND launcher_locale_test)

# the time zone a prefix gets from the host's /etc/localtime, and when its own stays
add_executable(launcher_timezone_test ${CMAKE_SOURCE_DIR}/tests/launcher/timezone.c launcher-timezone.c)
target_include_directories(launcher_timezone_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME launcher_timezone COMMAND launcher_timezone_test)

# conditional links from host sockets and Kerberos configuration into the prefix
add_executable(launcher_hostlink_test ${CMAKE_SOURCE_DIR}/tests/launcher/hostlink.c launcher-hostlink.c)
target_include_directories(launcher_hostlink_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME launcher_hostlink COMMAND launcher_hostlink_test)

# how the launcher names the host's PulseAudio files for the guest
add_executable(launcher_pulse_test ${CMAKE_SOURCE_DIR}/tests/launcher/pulse.c launcher-pulse.c)
target_include_directories(launcher_pulse_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME launcher_pulse COMMAND launcher_pulse_test)

# how a host file is named in the guest (darling open, program paths)
add_executable(launcher_path_test ${CMAKE_SOURCE_DIR}/tests/launcher/path.c launcher-path.c)
target_include_directories(launcher_path_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_BINARY_DIR}/src/include)
add_test(NAME launcher_path COMMAND launcher_path_test)
set_tests_properties(launcher_path PROPERTIES ENVIRONMENT TMPDIR=${CMAKE_CURRENT_BINARY_DIR})

# which arguments of "darling open" name host files and which belong to open(1)
add_executable(launcher_openargs_test ${CMAKE_SOURCE_DIR}/tests/launcher/openargs.c launcher-openargs.c)
target_include_directories(launcher_openargs_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME launcher_openargs COMMAND launcher_openargs_test)

# the temporary directory choice and the link in the prefix
add_executable(launcher_tmp_test ${CMAKE_SOURCE_DIR}/tests/launcher/tmp.c launcher-tmp.c)
target_include_directories(launcher_tmp_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME launcher_tmp COMMAND launcher_tmp_test)

# the split shared cache export decision and the pre-rebased directory
add_executable(launcher_splitcache_test ${CMAKE_SOURCE_DIR}/tests/launcher/splitcache.c launcher-splitcache.c)
target_include_directories(launcher_splitcache_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME launcher_splitcache COMMAND launcher_splitcache_test)

# the prefix's tmp and var directories become links to private/tmp and private/var
add_executable(launcher_prefix_links_test ${CMAKE_SOURCE_DIR}/tests/launcher/prefix-links.c launcher-tmp.c)
target_include_directories(launcher_prefix_links_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME launcher_prefix_links COMMAND launcher_prefix_links_test)

# the launcher's mode selection, install prefix and user name rules, and the process tree walk
add_executable(launcher_mode_test ${CMAKE_SOURCE_DIR}/tests/launcher/mode.c launcher-mode.c launcher-server.c)
target_include_directories(launcher_mode_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME launcher_mode COMMAND launcher_mode_test)
# the same for a launcher installed into another directory than bin
add_executable(launcher_mode_bindir_test ${CMAKE_SOURCE_DIR}/tests/launcher/mode.c launcher-mode.c launcher-server.c)
target_include_directories(launcher_mode_bindir_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(launcher_mode_bindir_test PRIVATE LAUNCHER_BINDIR=\"program\")
add_test(NAME launcher_mode_bindir COMMAND launcher_mode_bindir_test)

# chooseFsMode(), cut out of darling.c: a used prefix is not switched to copy mode by itself
add_custom_command(
	OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/fallback.inc
	COMMAND sh ${CMAKE_SOURCE_DIR}/tests/launcher/extract-fallback.sh
		${CMAKE_CURRENT_SOURCE_DIR}/darling.c ${CMAKE_CURRENT_BINARY_DIR}/fallback.inc
	DEPENDS ${CMAKE_SOURCE_DIR}/tests/launcher/extract-fallback.sh ${CMAKE_CURRENT_SOURCE_DIR}/darling.c
	VERBATIM
)
add_executable(launcher_fallback_test ${CMAKE_SOURCE_DIR}/tests/launcher/fallback.c launcher-mode.c
	${CMAKE_CURRENT_BINARY_DIR}/fallback.inc)
target_include_directories(launcher_fallback_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR})
add_test(NAME launcher_fallback COMMAND launcher_fallback_test)

# how the rootless launcher examines and joins the container's namespaces
add_executable(launcher_rootless_ns_test ${CMAKE_SOURCE_DIR}/tests/launcher/rootless-ns.c launcher-server.c)
target_include_directories(launcher_rootless_ns_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME launcher_rootless_ns COMMAND launcher_rootless_ns_test)

# the setuid launcher's prefix path and socket path checks
add_executable(launcher_prefix_test ${CMAKE_SOURCE_DIR}/tests/launcher/prefix.c launcher-prefix.c)
target_include_directories(launcher_prefix_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME launcher_prefix COMMAND launcher_prefix_test)

# when the launcher hands a program of an emulated architecture to muvm; the test models an
# arm64 host with x86_64 and i386 guests whatever the build host is
add_executable(launcher_muvm_trampoline_test
	${CMAKE_SOURCE_DIR}/tests/launcher/muvm-trampoline.c muvm-trampoline.c)
target_include_directories(launcher_muvm_trampoline_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(launcher_muvm_trampoline_test PRIVATE
	DARLING_TARGET_NATIVE_SLICE=DARLING_TARGET_SLICE_ARM64 DARLING_EMU_GUEST_X86_64=1 DARLING_EMU_GUEST_I386=1
	DARLING_EMU_GUEST_PPC=1)
add_test(NAME launcher_muvm_trampoline COMMAND launcher_muvm_trampoline_test)

# the same host without a ppc guest: a ppc program is not handed to muvm
add_executable(launcher_muvm_trampoline_noppc_test
	${CMAKE_SOURCE_DIR}/tests/launcher/muvm-trampoline.c muvm-trampoline.c)
target_include_directories(launcher_muvm_trampoline_noppc_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(launcher_muvm_trampoline_noppc_test PRIVATE
	DARLING_TARGET_NATIVE_SLICE=DARLING_TARGET_SLICE_ARM64 DARLING_EMU_GUEST_X86_64=1 DARLING_EMU_GUEST_I386=1)
add_test(NAME launcher_muvm_trampoline_noppc COMMAND launcher_muvm_trampoline_noppc_test)

# the setuid launcher's checks before it joins the server's mount namespace
add_executable(launcher_server_test ${CMAKE_SOURCE_DIR}/tests/launcher/server.c launcher-server.c)
target_include_directories(launcher_server_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME launcher_server COMMAND launcher_server_test)

# existing prefixes must be initialized Darling trees; empty directories are safe to initialize
add_executable(launcher_prefix_state_test ${CMAKE_SOURCE_DIR}/tests/launcher/prefix-state.c)
target_include_directories(launcher_prefix_state_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME launcher_prefix_state COMMAND launcher_prefix_state_test)

# `darling prefix`: the marker, the kinds of directory a prefix command works from, and the tree
# removal behind `prefix delete` (links are never followed)
add_executable(launcher_marker_test ${CMAKE_SOURCE_DIR}/tests/launcher/marker.c launcher-marker.c)
target_include_directories(launcher_marker_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME launcher_marker COMMAND launcher_marker_test)

# named profile selection is pure path construction and validation
add_executable(launcher_profile_prefix_test ${CMAKE_SOURCE_DIR}/tests/launcher/profile-prefix.c)
target_include_directories(launcher_profile_prefix_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME launcher_profile_prefix COMMAND launcher_profile_prefix_test)

# `darling status` renders facts it is given as one JSON document, and the probes it gathers them
# with read files this test makes itself
add_executable(launcher_status_test ${CMAKE_SOURCE_DIR}/tests/launcher/status.c launcher-status.c launcher-mode.c)
target_include_directories(launcher_status_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME launcher_status COMMAND launcher_status_test)

# Refusing a second init must precede all prefix mutation when a server is live.
find_package(Python3 QUIET COMPONENTS Interpreter)
if (Python3_Interpreter_FOUND)
	# The document `darling status --json` prints has to be readable by a real JSON parser.
	add_test(NAME launcher_status_json
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/launcher/status-json.py $<TARGET_FILE:launcher_status_test>)
	add_test(NAME binfmt_host_config
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/binfmt-config.py
			${CMAKE_CURRENT_BINARY_DIR}/darling.conf ${CMAKE_INSTALL_PREFIX}/libexec/darling/bin/darling-binfmt)
	add_test(NAME darling_binfmt_helper
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/binfmt-helper.py
			$<TARGET_FILE:darling-binfmt-test> $<TARGET_FILE:darling-binfmt-stub>
			${Darling_binfmt_test_dir}/launcher ${Darling_binfmt_test_dir}/mldr)
	add_test(NAME darling_binfmt_launcher_env
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/binfmt-launcher.py
			${CMAKE_SOURCE_DIR}/src/startup/darling.c --run)
	add_test(NAME launcher_missing_init
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/launcher/test-missing-init.py
			${CMAKE_SOURCE_DIR}/src/startup/darling.c --run)
	# a darlingserver that exited but was not reaped is no server
	add_test(NAME launcher_stale_init_pid
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/launcher/stale-init-pid.py
			${CMAKE_SOURCE_DIR}/src/startup)
	# the pty forwarding of `darling shell` must not lose input or output
	add_test(NAME launcher_shell_loop
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/launcher/shell-loop.py
			${CMAKE_SOURCE_DIR}/src/startup/darling.c --cc ${CMAKE_C_COMPILER})
	# several first starts of one new prefix at once, with the installed system
	add_test(NAME launcher_concurrent_first_start
		COMMAND sh ${CMAKE_SOURCE_DIR}/tests/launcher/concurrent-first-start.sh $<TARGET_FILE:darling>)
	set_tests_properties(launcher_concurrent_first_start PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
endif()
# shellspawn's accept loop, with shellspawn.c built for the host as it is and
# accept, usleep, perror and fork replaced through the linker. shellspawn.c
# includes <sys/event.h> without using kqueue, so an empty one stands in.
darling_write_if_different(${CMAKE_CURRENT_BINARY_DIR}/shellspawn-host-include/sys/event.h
	"/* empty: shellspawn.c makes no kqueue calls */\n")
add_executable(shellspawn_accept_test
	${CMAKE_SOURCE_DIR}/tests/shellspawn/accept-loop.c
	${CMAKE_SOURCE_DIR}/src/shellspawn/shellspawn.c
	${CMAKE_SOURCE_DIR}/src/shellspawn/duct_signals.c)
set_source_files_properties(${CMAKE_SOURCE_DIR}/src/shellspawn/shellspawn.c
	PROPERTIES COMPILE_DEFINITIONS main=shellspawn_main)
target_include_directories(shellspawn_accept_test PRIVATE
	${CMAKE_SOURCE_DIR}/src/shellspawn
	${CMAKE_CURRENT_BINARY_DIR}/shellspawn-host-include)
target_link_options(shellspawn_accept_test PRIVATE
	-Wl,--wrap=accept,--wrap=usleep,--wrap=perror,--wrap=fork)
add_test(NAME shellspawn_accept COMMAND shellspawn_accept_test)

# SHELLSPAWN_CLEARENV: the command does not get what shellspawn inherited
add_executable(shellspawn_clear_env_test
	${CMAKE_SOURCE_DIR}/tests/shellspawn/clear-env.c
	${CMAKE_SOURCE_DIR}/src/shellspawn/shellspawn.c
	${CMAKE_SOURCE_DIR}/src/shellspawn/duct_signals.c)
target_include_directories(shellspawn_clear_env_test PRIVATE
	${CMAKE_SOURCE_DIR}/src/shellspawn
	${CMAKE_CURRENT_BINARY_DIR}/shellspawn-host-include)
add_test(NAME shellspawn_clear_env COMMAND shellspawn_clear_env_test)

# darling-prefsd runs inside the prefix (src/prefsd); its checks on the
# preferences files and values are plain C and are tested on the host
add_executable(prefsd_validate_test ${CMAKE_SOURCE_DIR}/tests/prefsd/validate.c ${CMAKE_SOURCE_DIR}/src/prefsd/prefsd-validate.c)
target_include_directories(prefsd_validate_test PRIVATE ${CMAKE_SOURCE_DIR}/src/prefsd)
add_test(NAME prefsd_validate COMMAND prefsd_validate_test)

# Builds shellspawn.c on the host with a test harness and checks where
# forwarded signals are delivered
find_package(Python3 QUIET COMPONENTS Interpreter)
if (Python3_Interpreter_FOUND)
	add_test(NAME shellspawn_forwarded_signals
		COMMAND ${CMAKE_COMMAND} -E env CC=${CMAKE_C_COMPILER}
			${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/shellspawn/forwarded-signals.py ${CMAKE_SOURCE_DIR})
endif()

add_subdirectory(mldr)

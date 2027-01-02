project(mldr)

cmake_minimum_required(VERSION 3.13)

include_directories(include)
# Darling's private commpage capability bits (darling/commpage_caps.h)
include_directories(${CMAKE_SOURCE_DIR}/src/external/xnu/darling/include)

set_source_files_properties(${CMAKE_BINARY_DIR}/src/external/darlingserver/src/rpc.c PROPERTIES
	GENERATED TRUE
)

add_library(mldr_dserver_rpc STATIC ${CMAKE_BINARY_DIR}/src/external/darlingserver/src/rpc.c)

add_dependencies(mldr_dserver_rpc generate_dserver_rpc_wrappers)

target_compile_options(mldr_dserver_rpc PRIVATE -include ${CMAKE_CURRENT_SOURCE_DIR}/resources/dserver-rpc-defs.h)
add_dependencies(mldr_dserver_rpc rtsig_h)
target_include_directories(mldr_dserver_rpc PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/..)

set(mldr_sources
	mldr.c
	socket_bitmap.c
	image_protection.c
	interpreter_path.c
	dylinker_path.c
	fat_slice.c
	slice_choice.c
	exec_target.c
	emu/emu_external.c
	emu/ppc/emu_ppc_model.c
	exec_policy.c
	commpage.c
	tsd_rewrite.c
	elfcalls/elfcalls.c
	elfcalls/dlopen_host.c
	elfcalls/native_fork.c
	elfcalls/threads.c
	elfcalls/thread_stack.c
	elfcalls/write_watch.c
	elfcalls/host_file.c
)

if (NOT CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
	list(APPEND mldr_sources cpu_caps_x86.c)
endif()

# The PipeWire client as a host library, libdarling-pwclient.so: CoreAudio and capture of every architecture use it through
# libdarling-pwclient.dylib, the i386 and ppc slices through the host library bridge (emu/hostlib/pwclient.hostlib).
if (HAVE_PIPEWIRE_LIBRARY)
	add_library(darling-pwclient-elf SHARED
		${CMAKE_SOURCE_DIR}/src/libpipewire/pipe_client.c
		${CMAKE_SOURCE_DIR}/src/libpipewire/pipe_volume.c
		${CMAKE_SOURCE_DIR}/src/libpipewire/pipe_audio_info.c)
	set_target_properties(darling-pwclient-elf PROPERTIES OUTPUT_NAME "darling-pwclient")
	target_include_directories(darling-pwclient-elf PRIVATE ${CMAKE_SOURCE_DIR}/src/libpipewire/include
		${PIPEWIRE_INCLUDE_DIR} ${PC_PIPEWIRE_INCLUDE_DIRS})
	target_compile_definitions(darling-pwclient-elf PRIVATE _GNU_SOURCE)
	target_link_libraries(darling-pwclient-elf PRIVATE ${PIPEWIRE_ELF_LIBRARY} ${CMAKE_DL_LIBS})
	target_link_options(darling-pwclient-elf PRIVATE -Wl,--no-undefined)
	install(TARGETS darling-pwclient-elf DESTINATION libexec/darling/lib)
endif()

add_subdirectory(host-heif)

add_executable(mldr ${mldr_sources})
set_source_files_properties(tsd_rewrite.c PROPERTIES COMPILE_OPTIONS "-O2")

add_subdirectory(host-svg)
add_subdirectory(host-sane)

# the emulation layer, with the guest architectures src/startup/CMakeLists.txt chose for this host
if (DARLING_EMU_GUESTS)
	enable_language(ASM)
	# the host-library descriptions (emu/emu_hostlib.h, generated into emu/hostlib/gen) and the i386 calls through them
	set(MLDR_EMU_HOSTLIB_SOURCES
		emu/emu_hostlib.c
		emu/hostlib/gen/FreeType.c
		emu/hostlib/gen/fontconfig.c
		emu/hostlib/gen/png.c
		emu/hostlib/gen/jpeg.c
		emu/hostlib/gen/jpeg62.c
		emu/hostlib/gen/gif.c
		emu/hostlib/gen/tiff.c
		emu/hostlib/gen/X11.c
		emu/hostlib/gen/XRandR.c
		emu/hostlib/gen/Xi.c
		emu/hostlib/gen/Xcursor.c
		emu/hostlib/gen/Xext.c
		emu/hostlib/gen/Xtst.c
		emu/hostlib/gen/xkbfile.c
		emu/hostlib/gen/EGL.c
		emu/hostlib/gen/dbus.c
		emu/hostlib/gen/wayland_client.c
		emu/hostlib/gen/wayland_cursor.c
		emu/hostlib/gen/wayland_egl.c
		emu/hostlib/gen/xkbcommon.c
		emu/hostlib/gen/pulse.c
		emu/hostlib/gen/pipewire.c emu/hostlib/gen/pwclient.c
		emu/hostlib/gen/ffmpeg.c
		emu/hostlib/gen/ffmpeg8.c
		emu/hostlib/gen/ffmpeg7.c
		emu/hostlib/gen/ffmpeg6.c
		emu/hostlib/gen/m68k.c
		emu/hostlib/gen/heif.c
		emu/hostlib/gen/svg.c
		emu/hostlib/gen/sane.c
		emu/hostlib/gen/GL.c
		emu/emu_hostlib_x11.c
		emu/emu_hostlib32.c
		emu/emu_hostlib32_thunks.c
		emu/emu_hostlib32_x11.c
		emu/emu_hostlib32_dbus.c
		emu/emu_hostlib32_wayland.c
		emu/emu_hostlib32_pulse.c
		emu/emu_hostlib32_ffmpeg.c
	)
	if (CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
		# the entry of the guest callbacks (the x86_64 hosts' is in the DARLING_EMU_COMPAT32 sources below)
		list(APPEND MLDR_EMU_HOSTLIB_SOURCES emu/emu_hostlib32_aarch64.S)
	endif()
	# what every backend uses, and the i386 guest's loader, elf_calls table, dlsym bridge and memory
	target_sources(mldr PRIVATE
		emu/emu_guest_common.c
		emu/emu_guest_alloc32.c
		emu/emu_lowheap32.c
		emu/emu_dlsym32.c
		emu/emu_dlsym32_sigs.c
		emu/emu_dlsym32_gl_sigs.c
		emu/emu_dlsym32_gl_be.c
		emu/emu_dlsym32_gl_map.c
		emu/emu_x11_thunks.c
		emu/emu_elfcalls32.c
		emu/emu_hostobj32.c
		emu/emu_x11_layout.c
		emu/emu_space32.c
		emu/emu_main32.c
		${MLDR_EMU_HOSTLIB_SOURCES}
		macho_swap.c
	)
	# mldr's malloc family replaces the C library's for every host library (emu/emu_lowheap32.h)
	target_link_options(mldr PRIVATE -Wl,--dynamic-list=${CMAKE_CURRENT_SOURCE_DIR}/emu/lowheap.dynlist)
	if (DARLING_EMU_COMPAT32)
		# x86_64 hosts: i386 code in compatibility mode, its Linux syscalls going to the kernel
		target_sources(mldr PRIVATE
			emu/emu_compat32.c
			emu/emu_compat32_signals.c
			emu/emu_compat32_x86_64.S
			emu/emu_compat32_backend.c
			emu/emu_sysv64_invoke.S
			emu/emu_hostlib32_x86_64.S
		)
	else()
		# aarch64 hosts: the FEX backend library, and the Linux syscalls of both guests translated
		target_sources(mldr PRIVATE
			emu/emu_elfcalls.c
			emu/emu_syscall.c
			emu/emu_syscall32.c
			emu/emu_abi32.c
			emu/emu_aapcs64_invoke.S
			emu/emu_engine.cpp
		)
		set_source_files_properties(emu/emu_engine.cpp PROPERTIES COMPILE_FLAGS "-std=c++17")
	endif()
	if (DARLING_EMU_PPC)
		# PowerPC guests: their i386 Linux syscalls translated, as on aarch64 hosts, and the PowerPC backend
		target_sources(mldr PRIVATE emu/ppc/emu_ppc.c emu/ppc/emu_ppc_align.c emu/ppc/emu_ppc_power.c emu/ppc/emu_ppc_lowmem.c emu/ppc/emu_ppc_commpage.c
			emu/ppc/emu_ppc_hostlib.c emu/ppc/emu_ppc_signals.c emu/ppc/emu_ppc_trace.c emu/ppc/emu_ppc_tick.c)
		if (DARLING_EMU_COMPAT32)
			target_sources(mldr PRIVATE
				emu/emu_syscall.c
				emu/emu_syscall32.c
				emu/emu_abi32.c
			)
		endif()
	endif()
endif()

target_compile_options(mldr PRIVATE -pthread)
target_link_options(mldr PRIVATE -pthread)

if (DARLING_ANDROID_HOST)
	# Bionic has no separate librt; its POSIX semaphores come from a separate library where it is provided.
	find_library(ANDROID_POSIX_SEMAPHORE_LIB android-posix-semaphore)
	target_link_libraries(mldr PRIVATE -ldl mldr_dserver_rpc -lm)
	if (ANDROID_POSIX_SEMAPHORE_LIB)
		target_link_libraries(mldr PRIVATE ${ANDROID_POSIX_SEMAPHORE_LIB})
	endif()
else()
	target_link_libraries(mldr PRIVATE -lrt -ldl mldr_dserver_rpc -lm)
endif()

install(TARGETS mldr DESTINATION libexec/darling/usr/libexec/darling)
install(PROGRAMS $<TARGET_FILE:mldr> DESTINATION libexec/darling/bin)

configure_file(darling.conf.in darling.conf @ONLY)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/darling.conf" DESTINATION lib/binfmt.d)

add_executable(mldr_socket_bitmap_test ${CMAKE_SOURCE_DIR}/tests/mldr/socket_bitmap.c socket_bitmap.c)
target_include_directories(mldr_socket_bitmap_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(mldr_socket_bitmap_test PRIVATE -pthread)
target_link_options(mldr_socket_bitmap_test PRIVATE -pthread)
add_test(NAME mldr_socket_bitmap COMMAND mldr_socket_bitmap_test)

add_executable(mldr_native_fork_test ${CMAKE_SOURCE_DIR}/tests/mldr/native_fork.c elfcalls/native_fork.c socket_bitmap.c)
target_include_directories(mldr_native_fork_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(mldr_native_fork_test PRIVATE -pthread)
target_link_options(mldr_native_fork_test PRIVATE -pthread)
add_test(NAME mldr_native_fork COMMAND mldr_native_fork_test)

add_executable(mldr_image_protection_test ${CMAKE_SOURCE_DIR}/tests/mldr/image_protection.c image_protection.c)
target_include_directories(mldr_image_protection_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME mldr_image_protection COMMAND mldr_image_protection_test)

add_executable(mldr_interpreter_path_test ${CMAKE_SOURCE_DIR}/tests/mldr/interpreter_path.c interpreter_path.c)
target_include_directories(mldr_interpreter_path_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME mldr_interpreter_path COMMAND mldr_interpreter_path_test)

add_executable(mldr_dylinker_path_test ${CMAKE_SOURCE_DIR}/tests/mldr/dylinker_path.c dylinker_path.c fat_slice.c)
target_include_directories(mldr_dylinker_path_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME mldr_dylinker_path COMMAND mldr_dylinker_path_test)

add_executable(mldr_fat_slice_test ${CMAKE_SOURCE_DIR}/tests/mldr/fat_slice.c fat_slice.c)
target_include_directories(mldr_fat_slice_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME mldr_fat_slice COMMAND mldr_fat_slice_test)

add_executable(mldr_slice_choice_test ${CMAKE_SOURCE_DIR}/tests/mldr/slice_choice.c slice_choice.c dylinker_path.c fat_slice.c)
target_include_directories(mldr_slice_choice_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mldr_slice_choice_test PRIVATE -ldl)
# its checks of mldr itself are written for the arm64 loader with these guests; without them the test counts as skipped
set(mldr_slice_choice_loader "")
if (CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64" AND "ppc" IN_LIST DARLING_EMU_GUESTS AND "i386" IN_LIST DARLING_EMU_GUESTS)
	set(mldr_slice_choice_loader $<TARGET_FILE:mldr>)
endif()
add_test(NAME mldr_slice_choice COMMAND mldr_slice_choice_test ${mldr_slice_choice_loader})
set_tests_properties(mldr_slice_choice PROPERTIES SKIP_RETURN_CODE 77)

# Launch Services' choice of what it refuses (LSRunnableSlices.h); plain C, so it is built with these host tests
add_executable(mldr_ls_runnable_slices_test ${CMAKE_SOURCE_DIR}/tests/mldr/ls_runnable_slices.c)
target_include_directories(mldr_ls_runnable_slices_test PRIVATE ${CMAKE_SOURCE_DIR}/src/frameworks/CoreServices/src/LaunchServices)
add_test(NAME mldr_ls_runnable_slices COMMAND mldr_ls_runnable_slices_test)

add_executable(mldr_exec_target_test ${CMAKE_SOURCE_DIR}/tests/mldr/exec_target.c exec_target.c)
target_include_directories(mldr_exec_target_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME mldr_exec_target COMMAND mldr_exec_target_test)

add_executable(mldr_rpc_arch_test ${CMAKE_SOURCE_DIR}/tests/mldr/rpc_arch.c)
target_include_directories(mldr_rpc_arch_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME mldr_rpc_arch COMMAND mldr_rpc_arch_test)

add_executable(mldr_emu_external_test ${CMAKE_SOURCE_DIR}/tests/mldr/emu_external.c emu/emu_external.c)
target_include_directories(mldr_emu_external_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME mldr_emu_external COMMAND mldr_emu_external_test)

# dlopen_host: libraries of Darling's own are found next to mldr's. The probe libraries are in <root>/lib, and the test is
# told two directories that mldr is installed in, <root>/bin and <root>/usr/libexec/darling.
set(dlopen_probe_root ${CMAKE_CURRENT_BINARY_DIR}/dlopen_host_probe)
file(MAKE_DIRECTORY ${dlopen_probe_root}/bin ${dlopen_probe_root}/usr/libexec/darling)
foreach (probe darling-dlopen-probe other-dlopen-probe)
	add_library(mldr_${probe} SHARED ${CMAKE_SOURCE_DIR}/tests/mldr/dlopen_host_probe.c)
	set_target_properties(mldr_${probe} PROPERTIES OUTPUT_NAME ${probe} LIBRARY_OUTPUT_DIRECTORY ${dlopen_probe_root}/lib)
endforeach ()
add_executable(mldr_dlopen_host_test ${CMAKE_SOURCE_DIR}/tests/mldr/dlopen_host.c elfcalls/dlopen_host.c)
target_include_directories(mldr_dlopen_host_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/elfcalls)
target_compile_definitions(mldr_dlopen_host_test PRIVATE PROBE_ROOT="${dlopen_probe_root}")
target_link_libraries(mldr_dlopen_host_test PRIVATE ${CMAKE_DL_LIBS})
add_dependencies(mldr_dlopen_host_test mldr_darling-dlopen-probe mldr_other-dlopen-probe)
add_test(NAME mldr_dlopen_host COMMAND mldr_dlopen_host_test)

add_executable(mldr_thread_stack_test ${CMAKE_SOURCE_DIR}/tests/mldr/thread_stack.c elfcalls/thread_stack.c)
target_include_directories(mldr_thread_stack_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/elfcalls)
if (DARLING_EMU_GUESTS)
	target_sources(mldr_thread_stack_test PRIVATE emu/emu_guest_alloc32.c)
	target_compile_options(mldr_thread_stack_test PRIVATE -pthread)
	target_link_options(mldr_thread_stack_test PRIVATE -pthread)
endif()
add_test(NAME mldr_thread_stack COMMAND mldr_thread_stack_test)
add_executable(mldr_apple_vector_test ${CMAKE_SOURCE_DIR}/tests/mldr/apple_vector.c)
target_include_directories(mldr_apple_vector_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/elfcalls)
add_test(NAME mldr_apple_vector COMMAND mldr_apple_vector_test)
set_tests_properties(mldr_apple_vector PROPERTIES SKIP_RETURN_CODE 77)
add_executable(mldr_stack_strings_test ${CMAKE_SOURCE_DIR}/tests/mldr/stack_strings.c)
target_include_directories(mldr_stack_strings_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/elfcalls)
add_test(NAME mldr_stack_strings COMMAND mldr_stack_strings_test)
set(mldr_commpage_test_sources ${CMAKE_SOURCE_DIR}/tests/mldr/commpage.c commpage.c)
if (NOT CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
	list(APPEND mldr_commpage_test_sources cpu_caps_x86.c)
endif()
add_executable(mldr_commpage_test ${mldr_commpage_test_sources})
target_include_directories(mldr_commpage_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME mldr_commpage COMMAND mldr_commpage_test)
set_tests_properties(mldr_commpage PROPERTIES SKIP_RETURN_CODE 77)

add_executable(mldr_tsd_rewrite_test ${CMAKE_SOURCE_DIR}/tests/mldr/tsd_rewrite.c tsd_rewrite.c)
target_include_directories(mldr_tsd_rewrite_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME mldr_tsd_rewrite COMMAND mldr_tsd_rewrite_test)

add_executable(mldr_segment_mapping_test ${CMAKE_SOURCE_DIR}/tests/mldr/segment_mapping.c exec_policy.c tsd_rewrite.c dylinker_path.c fat_slice.c)
target_include_directories(mldr_segment_mapping_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME mldr_segment_mapping COMMAND mldr_segment_mapping_test)

if (NOT CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
	add_executable(mldr_cpu_caps_x86_test ${CMAKE_SOURCE_DIR}/tests/mldr/cpu_caps_x86.c cpu_caps_x86.c)
	target_include_directories(mldr_cpu_caps_x86_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	add_test(NAME mldr_cpu_caps_x86 COMMAND mldr_cpu_caps_x86_test)
endif()

if (DARLING_EMU_GUESTS)
	# the direct copy of a bridged call's arguments (emu_guest_call_begin)
	add_executable(mldr_emu_call_page_test ${CMAKE_SOURCE_DIR}/tests/mldr/emu_call_page.c emu/emu_guest_common.c)
	target_include_directories(mldr_emu_call_page_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	add_test(NAME mldr_emu_call_page COMMAND mldr_emu_call_page_test)
	set_tests_properties(mldr_emu_call_page PROPERTIES SKIP_RETURN_CODE 77)
endif()

if (DARLING_EMU_GUESTS AND NOT DARLING_EMU_COMPAT32)
	# emu_bridge.c exercises the x86_64 syscall bridge and calls emu_linux_syscall_dispatch directly, which
	# emu_syscall.c defines only under DARLING_EMU_GUEST_X86_64, so the target cannot link without that guest.
	if ("x86_64" IN_LIST DARLING_EMU_GUESTS)
		add_executable(mldr_emu_bridge_test ${CMAKE_SOURCE_DIR}/tests/mldr/emu_bridge.c emu/emu_elfcalls.c emu/emu_syscall.c
			emu/emu_guest_common.c)
		target_include_directories(mldr_emu_bridge_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
		target_compile_options(mldr_emu_bridge_test PRIVATE -pthread)
		target_link_options(mldr_emu_bridge_test PRIVATE -pthread)
		target_link_libraries(mldr_emu_bridge_test PRIVATE -ldl)
		add_test(NAME mldr_emu_bridge COMMAND mldr_emu_bridge_test)
	endif()

	add_executable(mldr_emu_backend_paths_test ${CMAKE_SOURCE_DIR}/tests/mldr/emu_backend_paths.c
		emu/emu_elfcalls.c emu/emu_syscall.c emu/emu_guest_common.c emu/emu_guest_alloc32.c emu/emu_engine.cpp)
	target_include_directories(mldr_emu_backend_paths_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	set_target_properties(mldr_emu_backend_paths_test PROPERTIES LINKER_LANGUAGE CXX)
	target_compile_options(mldr_emu_backend_paths_test PRIVATE -pthread)
	target_link_options(mldr_emu_backend_paths_test PRIVATE -pthread)
	target_link_libraries(mldr_emu_backend_paths_test PRIVATE -ldl)
	add_test(NAME mldr_emu_backend_paths COMMAND mldr_emu_backend_paths_test)

	# emu_run_thread32 against two fake shims, one with the i386 entry point and one without
	foreach (fake_shim fake_shim fake_shim32)
		add_library(mldr_${fake_shim} MODULE ${CMAKE_SOURCE_DIR}/tests/mldr/emu_fake_backend.c)
		target_include_directories(mldr_${fake_shim} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
		set_target_properties(mldr_${fake_shim} PROPERTIES PREFIX "" OUTPUT_NAME ${fake_shim}
			LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/fake_shims)
	endforeach ()
	target_compile_definitions(mldr_fake_shim32 PRIVATE FAKE_RUN32)
	add_executable(mldr_emu_run32_test ${CMAKE_SOURCE_DIR}/tests/mldr/emu_run32.c
		emu/emu_elfcalls.c emu/emu_syscall.c emu/emu_guest_common.c emu/emu_guest_alloc32.c emu/emu_main32.c
		emu/emu_engine.cpp)
	target_include_directories(mldr_emu_run32_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	set_target_properties(mldr_emu_run32_test PROPERTIES LINKER_LANGUAGE CXX)
	target_compile_options(mldr_emu_run32_test PRIVATE -pthread)
	target_link_options(mldr_emu_run32_test PRIVATE -pthread)
	target_link_libraries(mldr_emu_run32_test PRIVATE -ldl)
	add_dependencies(mldr_emu_run32_test mldr_fake_shim mldr_fake_shim32)
	add_test(NAME mldr_emu_run32 COMMAND mldr_emu_run32_test)
	set_tests_properties(mldr_emu_run32 PROPERTIES
		ENVIRONMENT EMU_FAKE_BACKEND_DIR=${CMAKE_CURRENT_BINARY_DIR}/fake_shims)

	add_executable(mldr_emu_syscall32_test ${CMAKE_SOURCE_DIR}/tests/mldr/emu_syscall32.c emu/emu_syscall32.c
		emu/emu_abi32.c emu/emu_guest_alloc32.c emu/emu_aapcs64_invoke.S emu/emu_dlsym32.c emu/emu_dlsym32_sigs.c
		emu/emu_dlsym32_gl_sigs.c emu/emu_x11_thunks.c emu/emu_x11_layout.c emu/emu_elfcalls32.c emu/emu_hostobj32.c emu/emu_elfcalls.c emu/emu_syscall.c
		emu/emu_guest_common.c emu/emu_engine.cpp emu/emu_lowheap32.c ${MLDR_EMU_HOSTLIB_SOURCES})
	target_include_directories(mldr_emu_syscall32_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	set_target_properties(mldr_emu_syscall32_test PROPERTIES LINKER_LANGUAGE CXX)
	target_compile_options(mldr_emu_syscall32_test PRIVATE -pthread)
	target_link_options(mldr_emu_syscall32_test PRIVATE -pthread
		-Wl,--dynamic-list=${CMAKE_CURRENT_SOURCE_DIR}/emu/lowheap.dynlist)
	target_link_libraries(mldr_emu_syscall32_test PRIVATE ${CMAKE_DL_LIBS} m)
	add_test(NAME mldr_emu_syscall32 COMMAND mldr_emu_syscall32_test)

	add_executable(mldr_emu_x11_thunks_test ${CMAKE_SOURCE_DIR}/tests/mldr/emu_x11_thunks.c emu/emu_x11_thunks.c
		emu/emu_dlsym32.c emu/emu_dlsym32_sigs.c emu/emu_dlsym32_gl_sigs.c emu/emu_aapcs64_invoke.S emu/emu_guest_alloc32.c
		emu/emu_hostobj32.c emu/emu_x11_layout.c emu/emu_lowheap32.c ${MLDR_EMU_HOSTLIB_SOURCES})
	target_include_directories(mldr_emu_x11_thunks_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	target_compile_options(mldr_emu_x11_thunks_test PRIVATE -pthread)
	target_link_options(mldr_emu_x11_thunks_test PRIVATE -pthread
		-Wl,--dynamic-list=${CMAKE_CURRENT_SOURCE_DIR}/emu/lowheap.dynlist)
	target_link_libraries(mldr_emu_x11_thunks_test PRIVATE ${CMAKE_DL_LIBS})
	add_test(NAME mldr_emu_x11_thunks COMMAND mldr_emu_x11_thunks_test)

	add_executable(mldr_emu_hostlib32_callbacks_test ${CMAKE_SOURCE_DIR}/tests/mldr/emu_hostlib32_callbacks.c
		emu/emu_x11_thunks.c emu/emu_dlsym32.c emu/emu_dlsym32_sigs.c emu/emu_dlsym32_gl_sigs.c emu/emu_aapcs64_invoke.S
		emu/emu_guest_alloc32.c emu/emu_hostobj32.c emu/emu_x11_layout.c emu/emu_lowheap32.c ${MLDR_EMU_HOSTLIB_SOURCES})
	target_include_directories(mldr_emu_hostlib32_callbacks_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	target_compile_options(mldr_emu_hostlib32_callbacks_test PRIVATE -pthread)
	target_link_options(mldr_emu_hostlib32_callbacks_test PRIVATE -pthread
		-Wl,--dynamic-list=${CMAKE_CURRENT_SOURCE_DIR}/emu/lowheap.dynlist)
	target_link_libraries(mldr_emu_hostlib32_callbacks_test PRIVATE ${CMAKE_DL_LIBS})
	add_test(NAME mldr_emu_hostlib32_callbacks COMMAND mldr_emu_hostlib32_callbacks_test)

	add_executable(mldr_emu_abi32_test ${CMAKE_SOURCE_DIR}/tests/mldr/emu_abi32.c emu/emu_abi32.c)
	target_include_directories(mldr_emu_abi32_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	add_test(NAME mldr_emu_abi32 COMMAND mldr_emu_abi32_test)
endif()

# the memory_written elf call: which pages were written since the last look
add_executable(mldr_write_watch_test ${CMAKE_SOURCE_DIR}/tests/mldr/write_watch.c elfcalls/write_watch.c)
target_include_directories(mldr_write_watch_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mldr_write_watch_test PRIVATE -lpthread)
add_test(NAME mldr_write_watch COMMAND mldr_write_watch_test)
set_tests_properties(mldr_write_watch PROPERTIES SKIP_RETURN_CODE 77)

# the host FILEs that stand for the guest's
add_executable(mldr_host_file_test ${CMAKE_SOURCE_DIR}/tests/mldr/host_file.c elfcalls/host_file.c)
target_include_directories(mldr_host_file_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/elfcalls)
add_test(NAME mldr_host_file COMMAND mldr_host_file_test)

if (DARLING_EMU_GUESTS)
	add_executable(mldr_emu_hostobj32_test ${CMAKE_SOURCE_DIR}/tests/mldr/emu_hostobj32.c emu/emu_hostobj32.c
		emu/emu_guest_alloc32.c)
	target_include_directories(mldr_emu_hostobj32_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	target_compile_options(mldr_emu_hostobj32_test PRIVATE -pthread)
	target_link_options(mldr_emu_hostobj32_test PRIVATE -pthread)
	add_test(NAME mldr_emu_hostobj32 COMMAND mldr_emu_hostobj32_test)

	add_executable(mldr_emu_x11_layout_test ${CMAKE_SOURCE_DIR}/tests/mldr/emu_x11_layout.c emu/emu_x11_layout.c)
	target_include_directories(mldr_emu_x11_layout_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	add_test(NAME mldr_emu_x11_layout COMMAND mldr_emu_x11_layout_test)

	add_test(NAME mldr_emu_x11_layout_probe COMMAND ${CMAKE_SOURCE_DIR}/tests/mldr/emu-x11-layout-probe.sh)
	set_tests_properties(mldr_emu_x11_layout_probe PROPERTIES SKIP_RETURN_CODE 77)

	add_executable(mldr_emu_guest_alloc32_test ${CMAKE_SOURCE_DIR}/tests/mldr/guest_alloc32.c emu/emu_guest_alloc32.c)
	target_include_directories(mldr_emu_guest_alloc32_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	target_compile_options(mldr_emu_guest_alloc32_test PRIVATE -pthread)
	target_link_options(mldr_emu_guest_alloc32_test PRIVATE -pthread)
	add_test(NAME mldr_emu_guest_alloc32 COMMAND mldr_emu_guest_alloc32_test)

	# the host heap below 4 GiB: mldr replaces the C library's allocation functions (emu/emu_lowheap32.h)
	add_executable(mldr_emu_lowheap32_test ${CMAKE_SOURCE_DIR}/tests/mldr/lowheap32.c emu/emu_lowheap32.c
		emu/emu_guest_alloc32.c)
	target_include_directories(mldr_emu_lowheap32_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	target_compile_options(mldr_emu_lowheap32_test PRIVATE -pthread)
	target_link_options(mldr_emu_lowheap32_test PRIVATE -pthread
		-Wl,--dynamic-list=${CMAKE_CURRENT_SOURCE_DIR}/emu/lowheap.dynlist)
	target_link_libraries(mldr_emu_lowheap32_test PRIVATE -ldl)
	add_test(NAME mldr_emu_lowheap32 COMMAND mldr_emu_lowheap32_test)

	add_executable(mldr_emu_lowheap32_fork_test ${CMAKE_SOURCE_DIR}/tests/mldr/lowheap32_fork.c emu/emu_lowheap32.c
		emu/emu_guest_alloc32.c)
	target_include_directories(mldr_emu_lowheap32_fork_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	target_compile_options(mldr_emu_lowheap32_fork_test PRIVATE -pthread)
	target_link_options(mldr_emu_lowheap32_fork_test PRIVATE -pthread
		-Wl,--dynamic-list=${CMAKE_CURRENT_SOURCE_DIR}/emu/lowheap.dynlist)
	target_link_libraries(mldr_emu_lowheap32_fork_test PRIVATE -ldl)
	add_test(NAME mldr_emu_lowheap32_fork COMMAND mldr_emu_lowheap32_fork_test)
	set_tests_properties(mldr_emu_lowheap32_fork PROPERTIES TIMEOUT 60)

	# the same for a ppc guest, with the free_host_block elf call of elfcalls.c (which the test includes)
	add_executable(mldr_emu_lowheap32_ppc_test ${CMAKE_SOURCE_DIR}/tests/mldr/lowheap32_ppc.c emu/emu_lowheap32.c
		emu/emu_guest_alloc32.c elfcalls/dlopen_host.c elfcalls/host_file.c)
	target_include_directories(mldr_emu_lowheap32_ppc_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	target_compile_options(mldr_emu_lowheap32_ppc_test PRIVATE -pthread)
	target_link_options(mldr_emu_lowheap32_ppc_test PRIVATE -pthread
		-Wl,--dynamic-list=${CMAKE_CURRENT_SOURCE_DIR}/emu/lowheap.dynlist)
	target_link_libraries(mldr_emu_lowheap32_ppc_test PRIVATE -ldl)
	add_dependencies(mldr_emu_lowheap32_ppc_test generate_dserver_rpc_wrappers rtsig_h)
	add_test(NAME mldr_emu_lowheap32_ppc COMMAND mldr_emu_lowheap32_ppc_test)

	# a pointer of a host library's own struct that points at nothing mapped, converted for an i386 and a ppc32 guest
	add_executable(mldr_emu_hostlib32_indeterminate_ptr_test
		${CMAKE_SOURCE_DIR}/tests/mldr/emu_hostlib32_indeterminate_ptr.c
		emu/emu_x11_thunks.c emu/emu_dlsym32.c emu/emu_dlsym32_sigs.c emu/emu_dlsym32_gl_sigs.c emu/emu_guest_alloc32.c
		emu/emu_hostobj32.c emu/emu_x11_layout.c emu/emu_lowheap32.c ${MLDR_EMU_HOSTLIB_SOURCES})
	if (CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
		target_sources(mldr_emu_hostlib32_indeterminate_ptr_test PRIVATE emu/emu_aapcs64_invoke.S)
	else()
		target_sources(mldr_emu_hostlib32_indeterminate_ptr_test PRIVATE emu/emu_sysv64_invoke.S
			emu/emu_hostlib32_x86_64.S)
	endif()
	target_include_directories(mldr_emu_hostlib32_indeterminate_ptr_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	target_compile_options(mldr_emu_hostlib32_indeterminate_ptr_test PRIVATE -pthread)
	target_link_options(mldr_emu_hostlib32_indeterminate_ptr_test PRIVATE -pthread
		-Wl,--dynamic-list=${CMAKE_CURRENT_SOURCE_DIR}/emu/lowheap.dynlist)
	target_link_libraries(mldr_emu_hostlib32_indeterminate_ptr_test PRIVATE ${CMAKE_DL_LIBS} m)
	add_test(NAME mldr_emu_hostlib32_indeterminate_ptr COMMAND mldr_emu_hostlib32_indeterminate_ptr_test)

	# an array whose length only the library knows, and a buffer lent to a callback, with memory after them that goes
	add_executable(mldr_emu_hostlib32_open_array_test
		${CMAKE_SOURCE_DIR}/tests/mldr/emu_hostlib32_open_array.c
		emu/emu_x11_thunks.c emu/emu_dlsym32.c emu/emu_dlsym32_sigs.c emu/emu_dlsym32_gl_sigs.c emu/emu_guest_alloc32.c
		emu/emu_hostobj32.c emu/emu_x11_layout.c emu/emu_lowheap32.c ${MLDR_EMU_HOSTLIB_SOURCES})
	if (CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
		target_sources(mldr_emu_hostlib32_open_array_test PRIVATE emu/emu_aapcs64_invoke.S)
	else()
		target_sources(mldr_emu_hostlib32_open_array_test PRIVATE emu/emu_sysv64_invoke.S
			emu/emu_hostlib32_x86_64.S)
	endif()
	target_include_directories(mldr_emu_hostlib32_open_array_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	target_compile_options(mldr_emu_hostlib32_open_array_test PRIVATE -pthread)
	target_link_options(mldr_emu_hostlib32_open_array_test PRIVATE -pthread
		-Wl,--dynamic-list=${CMAKE_CURRENT_SOURCE_DIR}/emu/lowheap.dynlist)
	target_link_libraries(mldr_emu_hostlib32_open_array_test PRIVATE ${CMAKE_DL_LIBS} m)
	add_test(NAME mldr_emu_hostlib32_open_array COMMAND mldr_emu_hostlib32_open_array_test)

	# a string of a file that a host library has mapped above 4 GiB, with the host heap below it
	add_executable(mldr_emu_hostlib32_mapped_string_test
		${CMAKE_SOURCE_DIR}/tests/mldr/emu_hostlib32_mapped_string.c
		emu/emu_x11_thunks.c emu/emu_dlsym32.c emu/emu_dlsym32_sigs.c emu/emu_dlsym32_gl_sigs.c emu/emu_guest_alloc32.c
		emu/emu_hostobj32.c emu/emu_x11_layout.c emu/emu_lowheap32.c ${MLDR_EMU_HOSTLIB_SOURCES})
	if (CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
		target_sources(mldr_emu_hostlib32_mapped_string_test PRIVATE emu/emu_aapcs64_invoke.S)
	else()
		target_sources(mldr_emu_hostlib32_mapped_string_test PRIVATE emu/emu_sysv64_invoke.S
			emu/emu_hostlib32_x86_64.S)
	endif()
	target_include_directories(mldr_emu_hostlib32_mapped_string_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	target_compile_options(mldr_emu_hostlib32_mapped_string_test PRIVATE -pthread)
	target_link_options(mldr_emu_hostlib32_mapped_string_test PRIVATE -pthread
		-Wl,--dynamic-list=${CMAKE_CURRENT_SOURCE_DIR}/emu/lowheap.dynlist)
	target_link_libraries(mldr_emu_hostlib32_mapped_string_test PRIVATE ${CMAKE_DL_LIBS} m)
	add_test(NAME mldr_emu_hostlib32_mapped_string COMMAND mldr_emu_hostlib32_mapped_string_test)

	# Wayland and xkbcommon opaque handles above 4 GiB with lowheap32 disabled
	add_library(mldr_mock_wl SHARED ${CMAKE_SOURCE_DIR}/tests/mldr/emu_hostlib32_wayland_handles.c)
	target_compile_definitions(mldr_mock_wl PRIVATE MOCK_WL_LIB=1)
	add_executable(mldr_emu_hostlib32_wayland_handles_test
		${CMAKE_SOURCE_DIR}/tests/mldr/emu_hostlib32_wayland_handles.c
		emu/emu_x11_thunks.c emu/emu_dlsym32.c emu/emu_dlsym32_sigs.c emu/emu_dlsym32_gl_sigs.c emu/emu_guest_alloc32.c
		emu/emu_hostobj32.c emu/emu_x11_layout.c emu/emu_lowheap32.c ${MLDR_EMU_HOSTLIB_SOURCES})
	if (CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
		target_sources(mldr_emu_hostlib32_wayland_handles_test PRIVATE emu/emu_aapcs64_invoke.S)
	else()
		target_sources(mldr_emu_hostlib32_wayland_handles_test PRIVATE emu/emu_sysv64_invoke.S
			emu/emu_hostlib32_x86_64.S)
	endif()
	target_include_directories(mldr_emu_hostlib32_wayland_handles_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	target_compile_options(mldr_emu_hostlib32_wayland_handles_test PRIVATE -pthread)
	target_link_options(mldr_emu_hostlib32_wayland_handles_test PRIVATE -pthread
		-Wl,--dynamic-list=${CMAKE_CURRENT_SOURCE_DIR}/emu/lowheap.dynlist)
	target_link_libraries(mldr_emu_hostlib32_wayland_handles_test PRIVATE mldr_mock_wl ${CMAKE_DL_LIBS} m)
	add_test(NAME mldr_emu_hostlib32_wayland_handles COMMAND mldr_emu_hostlib32_wayland_handles_test)
	set_tests_properties(mldr_emu_hostlib32_wayland_handles PROPERTIES
		ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:mldr_mock_wl>")
	# XIQueryDevice polymorphic XIAnyClassInfo* and EMU_HL_F_SAME host-heap pointers above 4 GiB with lowheap32 disabled
	add_executable(mldr_emu_hostlib32_xi_classes_test
		${CMAKE_SOURCE_DIR}/tests/mldr/emu_hostlib32_xi_classes.c
		emu/emu_x11_thunks.c emu/emu_dlsym32.c emu/emu_dlsym32_sigs.c emu/emu_dlsym32_gl_sigs.c emu/emu_guest_alloc32.c
		emu/emu_hostobj32.c emu/emu_x11_layout.c emu/emu_lowheap32.c ${MLDR_EMU_HOSTLIB_SOURCES})
	if (CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
		target_sources(mldr_emu_hostlib32_xi_classes_test PRIVATE emu/emu_aapcs64_invoke.S)
	else()
		target_sources(mldr_emu_hostlib32_xi_classes_test PRIVATE emu/emu_sysv64_invoke.S
			emu/emu_hostlib32_x86_64.S)
	endif()
	target_include_directories(mldr_emu_hostlib32_xi_classes_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	target_compile_options(mldr_emu_hostlib32_xi_classes_test PRIVATE -pthread)
	target_link_options(mldr_emu_hostlib32_xi_classes_test PRIVATE -pthread
		-Wl,--dynamic-list=${CMAKE_CURRENT_SOURCE_DIR}/emu/lowheap.dynlist)
	target_link_libraries(mldr_emu_hostlib32_xi_classes_test PRIVATE ${CMAKE_DL_LIBS} m)
	add_test(NAME mldr_emu_hostlib32_xi_classes COMMAND mldr_emu_hostlib32_xi_classes_test)

	# the host functions of the signature table a big-endian guest may call (string arguments) and may not (other pointers)
	add_executable(mldr_emu_dlsym32_string_args_test ${CMAKE_SOURCE_DIR}/tests/mldr/emu_dlsym32_string_args.c
		emu/emu_x11_thunks.c emu/emu_dlsym32.c emu/emu_dlsym32_sigs.c emu/emu_dlsym32_gl_sigs.c emu/emu_guest_alloc32.c
		emu/emu_hostobj32.c emu/emu_x11_layout.c emu/emu_lowheap32.c ${MLDR_EMU_HOSTLIB_SOURCES})
	if (CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
		target_sources(mldr_emu_dlsym32_string_args_test PRIVATE emu/emu_aapcs64_invoke.S)
	else()
		target_sources(mldr_emu_dlsym32_string_args_test PRIVATE emu/emu_sysv64_invoke.S emu/emu_hostlib32_x86_64.S)
	endif()
	target_include_directories(mldr_emu_dlsym32_string_args_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	target_compile_options(mldr_emu_dlsym32_string_args_test PRIVATE -pthread)
	target_link_options(mldr_emu_dlsym32_string_args_test PRIVATE -pthread
		-Wl,--dynamic-list=${CMAKE_CURRENT_SOURCE_DIR}/emu/lowheap.dynlist)
	target_link_libraries(mldr_emu_dlsym32_string_args_test PRIVATE ${CMAKE_DL_LIBS} m)
	add_test(NAME mldr_emu_dlsym32_string_args COMMAND mldr_emu_dlsym32_string_args_test)

	# the generated host-library descriptions against the host's headers
	find_package(Freetype)
	find_package(PNG)
	find_package(JPEG)
	find_package(GIF)
	find_package(TIFF)
	find_package(PkgConfig)
	pkg_check_modules(MLDR_TEST_FONTCONFIG fontconfig)
	if (FREETYPE_FOUND AND PNG_FOUND AND JPEG_FOUND AND GIF_FOUND AND TIFF_FOUND AND MLDR_TEST_FONTCONFIG_FOUND)
		add_executable(mldr_emu_hostlib_layout_test ${CMAKE_SOURCE_DIR}/tests/mldr/hostlib_layout.c emu/emu_hostlib.c
			emu/emu_hostlib_x11.c emu/hostlib/gen/FreeType.c emu/hostlib/gen/fontconfig.c emu/hostlib/gen/png.c
			emu/hostlib/gen/jpeg.c emu/hostlib/gen/jpeg62.c emu/hostlib/gen/gif.c emu/hostlib/gen/tiff.c emu/hostlib/gen/X11.c
			emu/hostlib/gen/XRandR.c emu/hostlib/gen/Xi.c emu/hostlib/gen/Xcursor.c emu/hostlib/gen/Xext.c
			emu/hostlib/gen/Xtst.c
			emu/hostlib/gen/xkbfile.c emu/hostlib/gen/EGL.c emu/hostlib/gen/dbus.c
			emu/hostlib/gen/wayland_client.c emu/hostlib/gen/wayland_cursor.c emu/hostlib/gen/wayland_egl.c
			emu/hostlib/gen/xkbcommon.c emu/hostlib/gen/pulse.c emu/hostlib/gen/pipewire.c emu/hostlib/gen/pwclient.c
			emu/hostlib/gen/ffmpeg.c emu/hostlib/gen/ffmpeg8.c emu/hostlib/gen/ffmpeg7.c emu/hostlib/gen/ffmpeg6.c emu/hostlib/gen/m68k.c emu/hostlib/gen/heif.c emu/hostlib/gen/svg.c emu/hostlib/gen/sane.c emu/hostlib/gen/GL.c)
		target_include_directories(mldr_emu_hostlib_layout_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}
			${FREETYPE_INCLUDE_DIRS} ${PNG_INCLUDE_DIRS} ${JPEG_INCLUDE_DIRS} ${GIF_INCLUDE_DIRS} ${TIFF_INCLUDE_DIRS}
			${MLDR_TEST_FONTCONFIG_INCLUDE_DIRS})
		target_link_options(mldr_emu_hostlib_layout_test PRIVATE -pthread)
		# the X11 libraries' structs too, when their headers are there
		# libdbus's too
		pkg_check_modules(MLDR_TEST_DBUS dbus-1)
		if (MLDR_TEST_DBUS_FOUND)
			target_compile_definitions(mldr_emu_hostlib_layout_test PRIVATE MLDR_TEST_DBUS=1)
			target_include_directories(mldr_emu_hostlib_layout_test PRIVATE ${MLDR_TEST_DBUS_INCLUDE_DIRS})
		endif()
		pkg_check_modules(MLDR_TEST_X11 x11 xrandr xi xcursor xext)
		if (MLDR_TEST_X11_FOUND)
			target_compile_definitions(mldr_emu_hostlib_layout_test PRIVATE MLDR_TEST_X11=1)
			target_include_directories(mldr_emu_hostlib_layout_test PRIVATE ${MLDR_TEST_X11_INCLUDE_DIRS})
		endif()
		add_test(NAME mldr_emu_hostlib_layout COMMAND mldr_emu_hostlib_layout_test)
	endif()

	# the i386 loader path: loader.c and stack.c on an i386 Mach-O, with the guest allocator and the commpage
	add_executable(mldr_i386_loader_test ${CMAKE_SOURCE_DIR}/tests/mldr/i386_loader.c exec_policy.c commpage.c
		emu/emu_space32.c emu/emu_guest_alloc32.c emu/emu_elfcalls32.c emu/emu_hostobj32.c macho_swap.c dylinker_path.c fat_slice.c)
	target_include_directories(mldr_i386_loader_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/tests/mldr)
	target_compile_options(mldr_i386_loader_test PRIVATE -pthread)
	target_link_options(mldr_i386_loader_test PRIVATE -pthread)
	add_test(NAME mldr_i386_loader COMMAND mldr_i386_loader_test)
	set_tests_properties(mldr_i386_loader PROPERTIES SKIP_RETURN_CODE 77)
	if (DARLING_EMU_PPC)
		# the guest space of a PowerPC process has its own commpage
		target_sources(mldr_i386_loader_test PRIVATE emu/ppc/emu_ppc_commpage.c emu/ppc/emu_ppc_model.c)
	endif()
endif()

if (DARLING_EMU_COMPAT32)
	# the stubs the i386 elf_calls table points to make far calls into the compatibility-mode backend
	target_sources(mldr_i386_loader_test PRIVATE emu/emu_compat32.c emu/emu_compat32_signals.c emu/emu_compat32_x86_64.S
		cpu_caps_x86.c)

	# i386 code in compatibility mode in a 64-bit process, without Darling: the mode switches, int $0x80 syscalls,
	# %fs and %gs, threads, fork, execve and signals (exits 77 when the kernel runs no 32-bit code). The guest
	# functions run at their link address, so the test is not position-independent.
	add_executable(mldr_emu_compat32_test ${CMAKE_SOURCE_DIR}/tests/mldr/emu_compat32.c
		${CMAKE_SOURCE_DIR}/tests/mldr/emu_compat32_guest.S emu/emu_compat32.c emu/emu_compat32_signals.c emu/emu_compat32_x86_64.S
		emu/emu_sysv64_invoke.S emu/emu_guest_alloc32.c)
	target_include_directories(mldr_emu_compat32_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	set_target_properties(mldr_emu_compat32_test PROPERTIES POSITION_INDEPENDENT_CODE OFF)
	target_compile_options(mldr_emu_compat32_test PRIVATE -pthread -fno-pie)
	target_link_options(mldr_emu_compat32_test PRIVATE -pthread -no-pie)
	add_test(NAME mldr_emu_compat32 COMMAND mldr_emu_compat32_test)
	add_test(NAME mldr_emu_compat32_no_fsgsbase COMMAND mldr_emu_compat32_test --no-fsgsbase)
	set_tests_properties(mldr_emu_compat32 mldr_emu_compat32_no_fsgsbase PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)
endif()

# FEX, the emulator backend for x86_64 and i386 guests on aarch64 hosts. FEXCore is not vendored: the build needs a FEX
# source tree and an already-built build tree of it, because the shim links FEXCore's
# static libraries and compiles with FEX's own define and include set.
#
# FEX does not install what the shim needs. Its install rules ship only the shared
# libFEXCore.so (which lacks the backend entry points darling_emu_*), the FEX
# binaries and data files: no headers, no static archives and no pkg-config or CMake
# package, so there is nothing for find_package or pkg-config to detect, and a distro
# package such as fex-emu cannot stand in for the trees.
#
# Locations are read, in order, from -DFEXCORE_SOURCE_DIR / -DFEXCORE_BUILD_DIR, from
# the environment variables of the same names, and for the build tree from
# <source>/build, which is where a plain `cmake -S . -B build` of FEX puts it.
option(WITH_FEXCORE "Build the FEX emulator backend, libdarling-fexcore.so (aarch64 hosts only)" OFF)

if (WITH_DYNARMIC)
	set(DYNARMIC_SOURCE_DIR "${CMAKE_SOURCE_DIR}/src/external/dynarmic"
		CACHE PATH "Source tree for the Dynarmic ARM64 backend")
	if (NOT IS_ABSOLUTE "${DYNARMIC_SOURCE_DIR}" OR NOT EXISTS "${DYNARMIC_SOURCE_DIR}/CMakeLists.txt")
		message(FATAL_ERROR "WITH_DYNARMIC needs an initialized Dynarmic source tree. "
			"Run git submodule update --init --recursive src/external/dynarmic, "
			"or set DYNARMIC_SOURCE_DIR to an absolute path.")
	endif()
	find_package(FFmpeg REQUIRED)
	add_subdirectory(emu/arm64)
	target_include_directories(mldr PRIVATE ${FFMPEG_INCLUDE_DIR})
	target_sources(mldr PRIVATE emu/arm64/emu_arm64.c emu/arm64/emu_arm64_signals.c emu/arm64/emu_arm64_blocking.c emu/arm64/emu_arm64_vm.c
		emu/arm64/emu_arm64_hostlib.c emu/arm64/emu_arm64_hostcall.c emu/arm64/emu_arm64_sysv.S
		emu/arm64/emu_arm64_syscalls.c)
	target_link_libraries(mldr PRIVATE atomic)
endif()

# The PowerPC backend, libdarling-ppc.so: Dolphin's PowerPC interpreter (src/external/dolphin-ppc, from
# darlinghq/darling-dolphin-ppc) behind the interface of emu/ppc/emu_ppc_backend.h. mldr loads it when it runs a
# PowerPC program (emu/ppc/emu_ppc.c), so that mldr itself does not depend on the C++ library.
if (DARLING_EMU_PPC)
	set(DOLPHIN_PPC_DIR ${CMAKE_SOURCE_DIR}/src/external/dolphin-ppc)
	if (NOT EXISTS ${DOLPHIN_PPC_DIR}/CMakeLists.txt)
		message(FATAL_ERROR "DARLING_EMU_GUESTS has ppc, which needs src/external/dolphin-ppc "
			"(git submodule update --init src/external/dolphin-ppc)")
	endif()
	add_subdirectory(emu/ppc/backend)

	add_executable(mldr_ppc_backend_test ${CMAKE_SOURCE_DIR}/tests/mldr/ppc_backend.c)
	target_include_directories(mldr_ppc_backend_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	target_link_libraries(mldr_ppc_backend_test PRIVATE darling-ppc)
	add_test(NAME mldr_ppc_backend COMMAND mldr_ppc_backend_test)
	set_tests_properties(mldr_ppc_backend PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-ppc>")
	# the same test on each core DARLING_PPC_CORE can name (the one above runs the default); the JIT is the host's, if
	# the dolphin-ppc checkout has it
	add_test(NAME mldr_ppc_backend_interpreter COMMAND mldr_ppc_backend_test)
	set_tests_properties(mldr_ppc_backend_interpreter PROPERTIES
		ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-ppc>;DARLING_PPC_CORE=interpreter")
	add_test(NAME mldr_ppc_backend_cached COMMAND mldr_ppc_backend_test)
	set_tests_properties(mldr_ppc_backend_cached PROPERTIES
		ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-ppc>;DARLING_PPC_CORE=cached")
	if (CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64|ARM64")
		set(PPC_JIT_SOURCE JitArm64/Jit.cpp)
	else()
		set(PPC_JIT_SOURCE Jit64/Jit.cpp)
	endif()
	if (EXISTS ${DOLPHIN_PPC_DIR}/Source/Core/Core/PowerPC/${PPC_JIT_SOURCE})
		add_test(NAME mldr_ppc_backend_jit COMMAND mldr_ppc_backend_test)
		set_tests_properties(mldr_ppc_backend_jit PROPERTIES
			ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-ppc>;DARLING_PPC_CORE=jit;DARLING_PPC_INTERPRETED_HITS=0")
	endif()

	# the native copy and compare calls, with their guest code compiled for ppc32 (the test loads the object), on each core
	set(PPC_COPY_GUEST ${CMAKE_CURRENT_BINARY_DIR}/ppc_native_copy_guest.o)
	add_custom_command(OUTPUT ${PPC_COPY_GUEST}
		COMMAND ${CMAKE_C_COMPILER} --target=powerpc-linux-gnu -mcpu=750 -O2 -ffreestanding -fno-builtin -fno-pic
			-I${CMAKE_SOURCE_DIR}/src/frameworks/CoreServices/src/CarbonCore
			-c -o ${PPC_COPY_GUEST} ${CMAKE_SOURCE_DIR}/tests/mldr/ppc_native_copy_guest.c
		DEPENDS ${CMAKE_SOURCE_DIR}/tests/mldr/ppc_native_copy_guest.c
			${CMAKE_SOURCE_DIR}/src/frameworks/CoreServices/src/CarbonCore/LeafMove.h
			${CMAKE_SOURCE_DIR}/src/frameworks/CoreServices/src/CarbonCore/LeafCompare.h
		VERBATIM)
	add_custom_target(mldr_ppc_native_copy_guest DEPENDS ${PPC_COPY_GUEST})
	add_executable(mldr_ppc_native_copy_test ${CMAKE_SOURCE_DIR}/tests/mldr/ppc_native_copy.c)
	add_dependencies(mldr_ppc_native_copy_test mldr_ppc_native_copy_guest)
	target_include_directories(mldr_ppc_native_copy_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	target_compile_options(mldr_ppc_native_copy_test PRIVATE -pthread)
	target_link_options(mldr_ppc_native_copy_test PRIVATE -pthread)
	target_link_libraries(mldr_ppc_native_copy_test PRIVATE darling-ppc)
	foreach (core interpreter cached jit)
		if (core STREQUAL jit AND NOT EXISTS ${DOLPHIN_PPC_DIR}/Source/Core/Core/PowerPC/${PPC_JIT_SOURCE})
			continue()
		endif()
		add_test(NAME mldr_ppc_native_copy_${core} COMMAND mldr_ppc_native_copy_test ${PPC_COPY_GUEST})
		set_tests_properties(mldr_ppc_native_copy_${core} PROPERTIES
			ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-ppc>;DARLING_PPC_CORE=${core};DARLING_PPC_INTERPRETED_HITS=0")
	endforeach()

	# misaligned floating-point loads and stores, lmw and stmw: the backend raises the alignment exception, and mldr's
	# emu_ppc_align.c carries the access out
	add_executable(mldr_ppc_align_test ${CMAKE_SOURCE_DIR}/tests/mldr/ppc_align.c emu/ppc/emu_ppc_align.c)
	target_include_directories(mldr_ppc_align_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	target_link_libraries(mldr_ppc_align_test PRIVATE darling-ppc)
	add_test(NAME mldr_ppc_align COMMAND mldr_ppc_align_test)
	set_tests_properties(mldr_ppc_align PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-ppc>")

	# the POWER instructions of the PowerPC 601 (MQ, mul, div, divs, doz, abs, nabs): the backend raises the illegal-instruction
	# exception, and mldr's emu_ppc_power.c carries the instruction out
	add_executable(mldr_ppc_power_test ${CMAKE_SOURCE_DIR}/tests/mldr/ppc_power.c emu/ppc/emu_ppc_power.c)
	target_include_directories(mldr_ppc_power_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	target_link_libraries(mldr_ppc_power_test PRIVATE darling-ppc)
	add_test(NAME mldr_ppc_power COMMAND mldr_ppc_power_test)
	set_tests_properties(mldr_ppc_power PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-ppc>")

	# the low-memory window of a classic process: the backend raises the data exception for an access below the first page,
	# and mldr's emu_ppc_lowmem.c carries it out against the backing store the process registered; on each core
	add_executable(mldr_ppc_lowmem_test ${CMAKE_SOURCE_DIR}/tests/mldr/ppc_lowmem.c emu/ppc/emu_ppc_lowmem.c)
	target_include_directories(mldr_ppc_lowmem_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	target_link_libraries(mldr_ppc_lowmem_test PRIVATE darling-ppc)
	foreach (core interpreter cached jit)
		if (core STREQUAL jit AND NOT EXISTS ${DOLPHIN_PPC_DIR}/Source/Core/Core/PowerPC/${PPC_JIT_SOURCE})
			continue()
		endif()
		add_test(NAME mldr_ppc_lowmem_${core} COMMAND mldr_ppc_lowmem_test)
		set_tests_properties(mldr_ppc_lowmem_${core} PROPERTIES
			ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:darling-ppc>;DARLING_PPC_CORE=${core}")
	endforeach()

	# the commpage of a PowerPC process: where it is, and its big-endian fields. The ppc tests are registered here, not
	# in the DARLING_EMU_GUESTS block: ppc guests run on x86_64 hosts only, and tests/mldr/run-emu-unit-tests.sh (aarch64)
	# runs every test of that block.
	add_executable(mldr_ppc_commpage_test ${CMAKE_SOURCE_DIR}/tests/mldr/ppc_commpage.c
		emu/ppc/emu_ppc_commpage.c emu/ppc/emu_ppc_model.c emu/emu_guest_alloc32.c)
	target_include_directories(mldr_ppc_commpage_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	target_compile_options(mldr_ppc_commpage_test PRIVATE -pthread)
	target_link_options(mldr_ppc_commpage_test PRIVATE -pthread)
	add_test(NAME mldr_ppc_commpage COMMAND mldr_ppc_commpage_test)
	foreach (cpu G3 G4)
		add_test(NAME mldr_ppc_commpage_${cpu} COMMAND mldr_ppc_commpage_test)
		set_tests_properties(mldr_ppc_commpage_${cpu} PROPERTIES ENVIRONMENT "DARLING_PPC_CPU=${cpu}")
	endforeach()

	# the processor of a PowerPC process: DARLING_PPC_CPU, or the default of the host
	add_executable(mldr_ppc_model_test ${CMAKE_SOURCE_DIR}/tests/mldr/ppc_model.c emu/ppc/emu_ppc_model.c)
	target_include_directories(mldr_ppc_model_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	target_compile_options(mldr_ppc_model_test PRIVATE -pthread)
	target_link_options(mldr_ppc_model_test PRIVATE -pthread)
	add_test(NAME mldr_ppc_model COMMAND mldr_ppc_model_test)

	# Every PowerPC interpreter test registered in this directory, built together so CI workflows
	# running `ctest -R mldr_ppc` cannot fall behind when a new test executable is added.
	add_custom_target(mldr_ppc_tests)
	function(_mldr_ppc_collect_tests)
		get_property(_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
		set(_count 0)
		foreach(_t IN LISTS _targets)
			get_target_property(_type ${_t} TYPE)
			if (_type STREQUAL "EXECUTABLE" AND _t MATCHES "^mldr_ppc_")
				add_dependencies(mldr_ppc_tests ${_t})
				math(EXPR _count "${_count} + 1")
			endif()
		endforeach()
		if (_count EQUAL 0)
			message(FATAL_ERROR "mldr_ppc_tests collected no targets")
		endif()
	endfunction()
	if (CMAKE_VERSION VERSION_GREATER_EQUAL "3.19")
		cmake_language(DEFER CALL _mldr_ppc_collect_tests)
	else()
		_mldr_ppc_collect_tests()
	endif()

	# the 68k engine of the classic Mac OS layer, which runs inside a PowerPC process
	add_subdirectory(emu/m68k)
endif()

if (WITH_FEXCORE)
	if (NOT DARLING_EMU_GUESTS)
		message(FATAL_ERROR "WITH_FEXCORE builds an emulator backend, but DARLING_EMU_GUESTS is empty")
	endif()
	if (NOT CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
		message(FATAL_ERROR "WITH_FEXCORE needs an aarch64 host: FEXCore emulates x86_64 on ARM")
	endif()

	if (NOT FEXCORE_SOURCE_DIR AND DEFINED ENV{FEXCORE_SOURCE_DIR})
		set(FEXCORE_SOURCE_DIR "$ENV{FEXCORE_SOURCE_DIR}")
	endif()
	if (NOT FEXCORE_BUILD_DIR AND DEFINED ENV{FEXCORE_BUILD_DIR})
		set(FEXCORE_BUILD_DIR "$ENV{FEXCORE_BUILD_DIR}")
	endif()
	# A relative path (easy to get from an environment variable) would resolve against this
	# directory in the EXISTS and REALPATH checks below, not against where it was typed.
	foreach (fexcore_var FEXCORE_SOURCE_DIR FEXCORE_BUILD_DIR)
		if (${fexcore_var} AND NOT IS_ABSOLUTE "${${fexcore_var}}")
			message(FATAL_ERROR "${fexcore_var}=${${fexcore_var}} must be an absolute path")
		endif()
	endforeach()
	if (NOT FEXCORE_SOURCE_DIR)
		message(FATAL_ERROR
			"WITH_FEXCORE needs a FEX source tree: pass -DFEXCORE_SOURCE_DIR=<path to a FEX checkout> "
			"or set the FEXCORE_SOURCE_DIR environment variable. FEX installs no headers or static "
			"libraries, so an installed FEX (fex-emu) cannot be used; clone https://github.com/FEX-Emu/FEX "
			"with its submodules and build it with clang (cmake -S . -B build -DBUILD_TESTING=OFF "
			"-DBUILD_THUNKS=OFF -DCMAKE_CXX_COMPILER=clang++ && cmake --build build).")
	endif()
	if (NOT EXISTS "${FEXCORE_SOURCE_DIR}/FEXCore/Source/Utils/AllocatorHooks.cpp"
		OR NOT EXISTS "${FEXCORE_SOURCE_DIR}/Source/Common/HostFeatures.cpp")
		message(FATAL_ERROR
			"FEXCORE_SOURCE_DIR=${FEXCORE_SOURCE_DIR} is not a FEX source tree "
			"(FEXCore/Source/Utils/AllocatorHooks.cpp or Source/Common/HostFeatures.cpp is missing; "
			"are the git submodules checked out?)")
	endif()
	if (NOT FEXCORE_BUILD_DIR AND EXISTS "${FEXCORE_SOURCE_DIR}/build/CMakeCache.txt")
		set(FEXCORE_BUILD_DIR "${FEXCORE_SOURCE_DIR}/build")
		message(STATUS "WITH_FEXCORE: FEXCORE_BUILD_DIR not set, using ${FEXCORE_BUILD_DIR}")
	endif()
	if (NOT FEXCORE_BUILD_DIR)
		message(FATAL_ERROR
			"WITH_FEXCORE needs a built FEX tree: pass -DFEXCORE_BUILD_DIR=<FEX build directory> "
			"or set the FEXCORE_BUILD_DIR environment variable (${FEXCORE_SOURCE_DIR}/build was not found)")
	endif()
	if (NOT EXISTS "${FEXCORE_BUILD_DIR}/CMakeCache.txt")
		message(FATAL_ERROR "FEXCORE_BUILD_DIR=${FEXCORE_BUILD_DIR} is not a CMake build directory")
	endif()

	# A build tree of some other FEX checkout would give generated headers that do not
	# match the sources compiled here.
	file(STRINGS "${FEXCORE_BUILD_DIR}/CMakeCache.txt" fexcore_home REGEX "^CMAKE_HOME_DIRECTORY:INTERNAL=")
	string(REGEX REPLACE "^CMAKE_HOME_DIRECTORY:INTERNAL=" "" fexcore_home "${fexcore_home}")
	get_filename_component(fexcore_home_real "${fexcore_home}" REALPATH)
	get_filename_component(fexcore_source_real "${FEXCORE_SOURCE_DIR}" REALPATH)
	if (NOT fexcore_home_real STREQUAL fexcore_source_real)
		message(FATAL_ERROR
			"FEXCORE_BUILD_DIR=${FEXCORE_BUILD_DIR} was configured from ${fexcore_home}, "
			"not from FEXCORE_SOURCE_DIR=${FEXCORE_SOURCE_DIR}")
	endif()

	if (NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
		message(FATAL_ERROR "WITH_FEXCORE needs clang++: FEXCore headers use clang-specific attributes")
	endif()

	foreach (fexcore_archive
		${FEXCORE_BUILD_DIR}/FEXCore/Source/libFEXCore.a
		${FEXCORE_BUILD_DIR}/FEXCore/Source/libFEXCore_Base.a
		${FEXCORE_BUILD_DIR}/External/cephes/libcephes_128bit.a
		${FEXCORE_BUILD_DIR}/External/SoftFloat-3e/libsoftfloat_3e.a)
		if (NOT EXISTS ${fexcore_archive})
			message(FATAL_ERROR
				"${fexcore_archive} is missing: FEXCORE_BUILD_DIR must point at a FEX build tree that was fully built "
				"(cmake --build ${FEXCORE_BUILD_DIR})")
		endif()
	endforeach()

	# FEX's headers are compiled with FMT_SHARED, and FEXCore uses xxhash. The shim compiles
	# against FEX's bundled fmt headers but links the system libfmt; a version mismatch
	# between the two is not detected here.
	find_library(FEXCORE_FMT_LIBRARY fmt)
	find_library(FEXCORE_XXHASH_LIBRARY xxhash)
	if (NOT FEXCORE_FMT_LIBRARY OR NOT FEXCORE_XXHASH_LIBRARY)
		message(FATAL_ERROR
			"WITH_FEXCORE needs the fmt and xxhash shared libraries "
			"(Debian/Ubuntu: libfmt-dev libxxhash-dev; Fedora: fmt-devel xxhash-devel; Arch: fmt xxhash)")
	endif()

	message(STATUS "WITH_FEXCORE: building libdarling-fexcore.so from FEX sources ${FEXCORE_SOURCE_DIR} and build tree ${FEXCORE_BUILD_DIR}")

	add_library(darling-fexcore SHARED
		emu/fex/darling_fexcore_adapter.cpp
		emu/fex/darling_fexcore_signals.cpp
		emu/fex/darling_fexcore_sigframe.cpp
		emu/fex/darling_fexcore_sigstack.cpp
		${FEXCORE_SOURCE_DIR}/FEXCore/Source/Utils/AllocatorHooks.cpp
		${FEXCORE_SOURCE_DIR}/Source/Common/HostFeatures.cpp
		${FEXCORE_SOURCE_DIR}/Source/Common/CPUInfo.cpp
		${FEXCORE_SOURCE_DIR}/Source/Common/Linux/LinuxVersion.cpp)

	target_include_directories(darling-fexcore PRIVATE
		${FEXCORE_BUILD_DIR}/FEXCore/Source
		${FEXCORE_SOURCE_DIR}/FEXCore/Source
		${FEXCORE_SOURCE_DIR}/Source
		${FEXCORE_BUILD_DIR}/Source
		${FEXCORE_BUILD_DIR}/generated
		${FEXCORE_SOURCE_DIR}/FEXCore/Source/IncludePrivate
		${FEXCORE_SOURCE_DIR}/FEXCore/include
		${FEXCORE_BUILD_DIR}/include
		${FEXCORE_SOURCE_DIR}/FEXHeaderUtils
		${FEXCORE_SOURCE_DIR}/CodeEmitter
		${FEXCORE_SOURCE_DIR}/External/cephes/include
		${FEXCORE_SOURCE_DIR}/External/SoftFloat-3e/include
		${FEXCORE_SOURCE_DIR}/External/SoftFloat-3e/include/SoftFloat-3e
		${FEXCORE_SOURCE_DIR}/External/unordered_dense/include
		${FEXCORE_SOURCE_DIR}/External/range-v3/include
		${FEXCORE_SOURCE_DIR}/External/zydis/include
		${FEXCORE_SOURCE_DIR}/External/fmt/include)

	# No -fno-exceptions: range-v3 (via HostFeatures.cpp) has unconditional `throw`s in templates,
	# which the CI clang rejects at definition time when exceptions are off; FEX builds these with them on.
	target_compile_options(darling-fexcore PRIVATE
		-O2 -std=gnu++20 -fPIC -fno-strict-aliasing -fwrapv -ffunction-sections
		-DARCHITECTURE_arm64=1
		-DFEXCORE_HAS_PRESERVE_ALL_ATTR=1
		"-DFEXCORE_PRESERVE_ALL_ATTR=__attribute__((preserve_all))"
		-DFEX_DISABLE_TELEMETRY=1
		-DFEX_HAS_PRESERVE_ALL_ATTR=1
		"-DFEX_PRESERVE_ALL_ATTR=__attribute__((preserve_all))"
		-DFMT_SHARED
		"-DGLOBAL_DATA_DIRECTORY=\"/usr/local/share/fex-emu/\""
		-DHAS_PROGRAM_INVOCATION_NAME=1
		-DHAS_SYSCALL_GETCPU=1
		-DHAS_SYSCALL_GETTID=1
		-DHAS_SYSCALL_RENAMEAT2=1
		-DHAS_SYSCALL_STATX=1
		-DHAS_SYSCALL_TGKILL=1
		"-DINLINE=static inline"
		-DINLINE_LEVEL=4
		-DJIT_ARM64
		-DSOFTFLOAT_BUILTIN_CLZ=1
		-DSOFTFLOAT_FAST_DIV32TO16=1
		-DSOFTFLOAT_FAST_DIV64TO32=1
		-DSOFTFLOAT_FAST_INT64=1
		-D_LARGEFILE64_SOURCE)

	target_link_options(darling-fexcore PRIVATE -Wl,--no-undefined)
	target_link_libraries(darling-fexcore PRIVATE
		-Wl,--start-group
		${FEXCORE_BUILD_DIR}/FEXCore/Source/libFEXCore.a
		${FEXCORE_BUILD_DIR}/FEXCore/Source/libFEXCore_Base.a
		${FEXCORE_BUILD_DIR}/External/cephes/libcephes_128bit.a
		${FEXCORE_BUILD_DIR}/External/SoftFloat-3e/libsoftfloat_3e.a
		-Wl,--end-group
		${FEXCORE_FMT_LIBRARY} ${FEXCORE_XXHASH_LIBRARY} -lpthread -ldl -lm -lrt)

	add_executable(mldr_fex_sigframe_layout_test ${CMAKE_SOURCE_DIR}/tests/mldr/fex_sigframe_layout.cpp)
	target_include_directories(mldr_fex_sigframe_layout_test PRIVATE
		${CMAKE_CURRENT_SOURCE_DIR} ${FEXCORE_SOURCE_DIR}/Source ${FEXCORE_SOURCE_DIR}/FEXCore/include)
	target_compile_options(mldr_fex_sigframe_layout_test PRIVATE -std=gnu++20)
	add_test(NAME mldr_fex_sigframe_layout COMMAND mldr_fex_sigframe_layout_test)

	install(TARGETS darling-fexcore DESTINATION libexec/darling/lib)
	install(FILES ${CMAKE_SOURCE_DIR}/THIRD-PARTY-NOTICES.md
		DESTINATION libexec/darling/usr/share/licenses/darling-fexcore)
	install(FILES ${FEXCORE_SOURCE_DIR}/LICENSE
		DESTINATION libexec/darling/usr/share/licenses/darling-fexcore RENAME LICENSE-FEX)
	install(FILES ${FEXCORE_SOURCE_DIR}/External/cephes/LICENSE
		DESTINATION libexec/darling/usr/share/licenses/darling-fexcore RENAME LICENSE-cephes)

	add_executable(mldr_emu_callbacks_test ${CMAKE_SOURCE_DIR}/tests/mldr/emu_callbacks.c
		emu/emu_elfcalls.c emu/emu_syscall.c emu/emu_guest_common.c emu/emu_guest_alloc32.c emu/emu_engine.cpp)
	target_include_directories(mldr_emu_callbacks_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
	set_target_properties(mldr_emu_callbacks_test PROPERTIES LINKER_LANGUAGE CXX)
	target_compile_options(mldr_emu_callbacks_test PRIVATE -pthread)
	target_link_options(mldr_emu_callbacks_test PRIVATE -pthread)
	target_link_libraries(mldr_emu_callbacks_test PRIVATE -ldl)
	add_dependencies(mldr_emu_callbacks_test darling-fexcore)
	# Exits 77 (skipped) on hosts whose page size is not 4 KB; run it inside muvm there.
	add_test(NAME mldr_emu_callbacks
		COMMAND mldr_emu_callbacks_test $<TARGET_FILE:darling-fexcore>)
	set_tests_properties(mldr_emu_callbacks PROPERTIES SKIP_RETURN_CODE 77)

	# The i386 and x86_64 guest programs through the shim (skipped unless the host has 4 KiB pages)
	add_test(NAME mldr_emu_guest
		COMMAND ${CMAKE_SOURCE_DIR}/tests/mldr/run-emu-guest-tests.sh $<TARGET_FILE:darling-fexcore>)
	set_tests_properties(mldr_emu_guest PROPERTIES SKIP_RETURN_CODE 77)
endif()

# mldr must refuse to start without a darlingserver socket path instead of falling back
# to an address nothing listens on; with a path it goes on to load the program.
add_test(NAME mldr_sockpath_missing COMMAND ${CMAKE_COMMAND} -E env --unset=__mldr_sockpath $<TARGET_FILE:mldr> /nonexistent)
add_test(NAME mldr_sockpath_empty COMMAND ${CMAKE_COMMAND} -E env --unset=__mldr_sockpath __mldr_sockpath= $<TARGET_FILE:mldr> /nonexistent)
set_tests_properties(mldr_sockpath_missing mldr_sockpath_empty PROPERTIES
	PASS_REGULAR_EXPRESSION "__mldr_sockpath is missing")
add_test(NAME mldr_sockpath_set COMMAND ${CMAKE_COMMAND} -E env --unset=__mldr_sockpath __mldr_sockpath=/nonexistent.sock $<TARGET_FILE:mldr> /nonexistent)
set_tests_properties(mldr_sockpath_set PROPERTIES
	PASS_REGULAR_EXPRESSION "Cannot open /nonexistent")

# Run the real layout retry path with injected mapping/environment/exec failures,
# natively and (below) as i386.
add_executable(mldr_layout_retry_test ${CMAKE_SOURCE_DIR}/tests/mldr/layout_retry.c)
add_dependencies(mldr_layout_retry_test generate_dserver_rpc_wrappers rtsig_h)
target_include_directories(mldr_layout_retry_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(mldr_layout_retry_test PRIVATE -ffunction-sections -fdata-sections)
target_link_options(mldr_layout_retry_test PRIVATE -Wl,--gc-sections)
add_test(NAME mldr_layout_retry COMMAND mldr_layout_retry_test)
set_tests_properties(mldr_layout_retry PROPERTIES TIMEOUT 15)

add_executable(mldr_special_env_test ${CMAKE_SOURCE_DIR}/tests/mldr/special_env.c dylinker_path.c fat_slice.c)
add_dependencies(mldr_special_env_test generate_dserver_rpc_wrappers rtsig_h)
target_include_directories(mldr_special_env_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(mldr_special_env_test PRIVATE -ffunction-sections -fdata-sections)
target_link_options(mldr_special_env_test PRIVATE -Wl,--gc-sections)
add_test(NAME mldr_special_env COMMAND mldr_special_env_test)

add_executable(mldr_macho_swap_test ${CMAKE_SOURCE_DIR}/tests/mldr/macho_swap.c macho_swap.c)
target_include_directories(mldr_macho_swap_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME mldr_macho_swap COMMAND mldr_macho_swap_test)

add_executable(mldr_exec_policy_test ${CMAKE_SOURCE_DIR}/tests/mldr/exec_policy.c exec_policy.c)
target_include_directories(mldr_exec_policy_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME mldr_exec_policy COMMAND mldr_exec_policy_test)

# The emulation layer's definitions (src/startup/CMakeLists.txt) for mldr and the tests that compile its
# code.
if (DARLING_EMU_DEFINITIONS)
	foreach (emu_target mldr mldr_thread_stack_test mldr_apple_vector_test mldr_stack_strings_test mldr_commpage_test mldr_segment_mapping_test
		mldr_emu_guest_alloc32_test mldr_i386_loader_test)
		target_compile_definitions(${emu_target} PRIVATE ${DARLING_EMU_DEFINITIONS})
	endforeach()
	if (DARLING_EMU_COMPAT32)
		target_compile_definitions(mldr_emu_compat32_test PRIVATE ${DARLING_EMU_DEFINITIONS})
	else()
		foreach (emu_target mldr_emu_backend_paths_test mldr_fake_shim mldr_fake_shim32
			mldr_emu_run32_test mldr_emu_syscall32_test mldr_emu_abi32_test)
			target_compile_definitions(${emu_target} PRIVATE ${DARLING_EMU_DEFINITIONS})
		endforeach()
		# mldr_emu_bridge_test exists only with the x86_64 guest, as above, and naming a target that does not
		# exist here is a configure error rather than a warning.
		if ("x86_64" IN_LIST DARLING_EMU_GUESTS)
			target_compile_definitions(mldr_emu_bridge_test PRIVATE ${DARLING_EMU_DEFINITIONS})
		endif()
	endif()
	if (WITH_FEXCORE)
		target_compile_definitions(mldr_emu_callbacks_test PRIVATE ${DARLING_EMU_DEFINITIONS})
	endif()
endif()

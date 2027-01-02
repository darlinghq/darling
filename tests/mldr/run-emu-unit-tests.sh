#!/usr/bin/env bash
# Builds and runs, with plain clang and no CMake, the host unit tests that the amd64 CI job never
# compiles: the emulation layer tests (registered in src/startup/mldr/CMakeLists.txt when the host has
# emulated guest architectures, aarch64 so far) and the launcher tests (src/startup/CMakeLists.txt). Neither needs FEX or
# a Darling build, so this runs on any aarch64 machine with clang, clang++ and python3. The one exception is the PowerPC
# backend test (mldr_ppc_backend): it builds the dolphin-ppc sources (src/external/dolphin-ppc, or DOLPHIN_PPC_DIR), which
# need the libfmt headers and libstdc++ 12 or later. Without that checkout it is skipped, loudly, and counted as skipped.
#
#   tests/mldr/run-emu-unit-tests.sh [BUILD_DIR]
#
# BUILD_DIR (default: a temporary directory, removed on exit) receives the test binaries.
# CC and CXX override the compilers. DOLPHIN_PPC_DIR names the dolphin-ppc checkout; when set, a directory without
# CMakeLists.txt fails the run instead of skipping the test. Prints "FAIL <test> (build|run)" for every failing test and
# exits 1 if there was one. The source lists below mirror the CMake targets; the last check
# fails when a launcher test, or a test of src/startup/mldr/CMakeLists.txt, is neither run here nor listed as not run.
#
# Flags match what the package build uses: RelWithDebInfo (-O2 -g; the package sets no build
# type and CMakeLists.txt defaults to it, with -DNDEBUG removed), -fPIC, and the include
# directories of src/startup and src/startup/mldr/include (mirroring CMake). The latter resolves
# to nothing without the src/external/cctools submodule, which this script does not need and CI
# does not check out, so loader.h compiles its fallback structs, not the cctools header.
# -Wall is stricter than the package.
set -u

root=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
cc=${CC:-clang}
cxx=${CXX:-clang++}

if [ "$(uname -m)" != aarch64 ] && [ "$(uname -m)" != arm64 ]; then
	echo "run-emu-unit-tests.sh: the emulation layer builds on aarch64 hosts only (this is $(uname -m))" >&2
	exit 2
fi

if [ $# -ge 1 ]; then
	out=$1
	mkdir -p "$out"
	out=$(cd "$out" && pwd)
else
	out=$(mktemp -d)
	trap 'rm -rf "$out"' EXIT
fi

# the emulation layer's definitions, as src/startup/CMakeLists.txt sets them for aarch64 hosts with ppc in DARLING_EMU_GUESTS
emu_defs=(-DDARLING_EMU=1 -DDARLING_EMU_GUEST_X86_64=1 -DDARLING_EMU_GUEST_I386=1 -DDARLING_EMU_GUEST_PPC=1)
cflags=(-std=gnu11 -g -O2 -fPIC -D_GNU_SOURCE -DMLDR_BUILD -DINSTALL_PREFIX='"/usr"' "${emu_defs[@]}" -Wall "-I$root/src/startup")
mldr_cflags=("${cflags[@]}" -pthread "-I$root/src/startup/mldr" "-I$root/src/startup/mldr/include")
emu_dir=$root/src/startup/mldr/emu
# the host-library descriptions and the i386 calls through them (MLDR_EMU_HOSTLIB_SOURCES), with the host heap below
# 4 GiB they use; the dynamic list makes the heap's malloc family the one every library calls, as in mldr
hostlib_srcs=("$emu_dir/emu_hostlib.c" "$emu_dir/emu_hostlib_x11.c" "$emu_dir"/hostlib/gen/*.c "$emu_dir/emu_hostlib32.c"
	"$emu_dir/emu_hostlib32_thunks.c" "$emu_dir/emu_hostlib32_x11.c" "$emu_dir/emu_hostlib32_dbus.c" "$emu_dir/emu_hostlib32_wayland.c" "$emu_dir/emu_hostlib32_pulse.c" "$emu_dir/emu_hostlib32_ffmpeg.c" "$emu_dir/emu_hostlib32_aarch64.S" "$emu_dir/emu_lowheap32.c")
lowheap_ldflags=("-Wl,--dynamic-list=$emu_dir/lowheap.dynlist")
failed=()
passed=0
skipped=0
covered_ctest=()

guard_fail() {
	echo "FAIL $1"
	failed+=("$1")
}

# run_test NAME BUILD_COMMAND...: builds, then runs "$out/NAME" from a scratch directory
run_test() {
	local name=$1
	shift
	local log=$out/$name.log
	echo "== $name"
	if ! "$@" -o "$out/$name" > "$log" 2>&1; then
		cat "$log"
		echo "FAIL $name (build)"
		failed+=("$name")
		return
	fi
	mkdir -p "$out/$name.cwd"
	(cd "$out/$name.cwd" && timeout -k 10 120 "$out/$name") > "$log" 2>&1
	local status=$?
	if [ $status = 0 ]; then
		passed=$((passed + 1))
	else
		cat "$log"
		if [ $status = 124 ]; then
			echo "FAIL $name (run: exit 124, a timeout after 120 s or the test's own status)"
		else
			echo "FAIL $name (run: exit status $status)"
		fi
		failed+=("$name")
	fi
}

# the architecture mldr checks in with darlingserver as: the guest's, not the aarch64 host's
run_test mldr_rpc_arch_test "$cc" "${mldr_cflags[@]}" "$root/tests/mldr/rpc_arch.c"
covered_ctest+=(mldr_rpc_arch)

# ARM64 TSD and CPU number instruction scanner/rewriter and Mach-O segment loader
run_test mldr_tsd_rewrite_test "$cc" "${mldr_cflags[@]}" "$root/tests/mldr/tsd_rewrite.c" "$root/src/startup/mldr/tsd_rewrite.c"
run_test mldr_segment_mapping_test "$cc" "${mldr_cflags[@]}" "$root/tests/mldr/segment_mapping.c" "$root/src/startup/mldr/exec_policy.c" "$root/src/startup/mldr/tsd_rewrite.c" "$root/src/startup/mldr/dylinker_path.c" "$root/src/startup/mldr/fat_slice.c"
covered_ctest+=(mldr_tsd_rewrite mldr_segment_mapping)

# which slice of a universal program this installation can run
run_test mldr_slice_choice_test "$cc" "${mldr_cflags[@]}" -DSLICE_CHOICE_UNITS_ONLY "$root/tests/mldr/slice_choice.c" "$root/src/startup/mldr/slice_choice.c" "$root/src/startup/mldr/dylinker_path.c" "$root/src/startup/mldr/fat_slice.c" -ldl
covered_ctest+=(mldr_slice_choice)

# the emulator backend bridge: the dlsym bridge and callback thunks, and the shim search order
run_test mldr_emu_bridge_test "$cc" "${mldr_cflags[@]}" \
	"$root/tests/mldr/emu_bridge.c" "$emu_dir/emu_elfcalls.c" "$emu_dir/emu_syscall.c" "$emu_dir/emu_guest_common.c" -ldl
covered_ctest+=(mldr_emu_bridge)

covered_ctest+=(mldr_emu_backend_paths)

# the i386 ABI structures and their conversion
run_test mldr_emu_abi32_test "$cc" "${mldr_cflags[@]}" "$root/tests/mldr/emu_abi32.c" "$emu_dir/emu_abi32.c"
covered_ctest+=(mldr_emu_abi32)

# the low-memory allocator of the 32-bit guest: plain C, maps real memory below 4 GiB
run_test mldr_emu_guest_alloc32_test "$cc" "${mldr_cflags[@]}" \
	"$root/tests/mldr/guest_alloc32.c" "$emu_dir/emu_guest_alloc32.c"
covered_ctest+=(mldr_emu_guest_alloc32)

# the arena and handle table the i386 bridge hands host data and host pointers to the guest through
run_test mldr_emu_hostobj32_test "$cc" "${mldr_cflags[@]}" \
	"$root/tests/mldr/emu_hostobj32.c" "$emu_dir/emu_hostobj32.c" "$emu_dir/emu_guest_alloc32.c"
covered_ctest+=(mldr_emu_hostobj32)

# the thunk flavour of a dlsym32 slot and the Display-free X11 stubs; stands in for the guest copy hooks, needs no libX11
run_test mldr_emu_x11_thunks_test "$cc" "${mldr_cflags[@]}" "$root/tests/mldr/emu_x11_thunks.c" "$emu_dir/emu_x11_thunks.c" \
	"$emu_dir/emu_dlsym32.c" "$emu_dir/emu_dlsym32_sigs.c" "$emu_dir/emu_dlsym32_gl_sigs.c" "$emu_dir/emu_aapcs64_invoke.S" \
	"$emu_dir/emu_guest_alloc32.c" "$emu_dir/emu_hostobj32.c" "$emu_dir/emu_x11_layout.c" \
	"${hostlib_srcs[@]}" "${lowheap_ldflags[@]}" -ldl
covered_ctest+=(mldr_emu_x11_thunks)

# the callbacks of the host-library bridge: host function pointers that call guest code, called from C as a library would
run_test mldr_emu_hostlib32_callbacks_test "$cc" "${mldr_cflags[@]}" "$root/tests/mldr/emu_hostlib32_callbacks.c" \
	"$emu_dir/emu_x11_thunks.c" "$emu_dir/emu_dlsym32.c" "$emu_dir/emu_dlsym32_sigs.c" "$emu_dir/emu_dlsym32_gl_sigs.c" \
	"$emu_dir/emu_aapcs64_invoke.S" "$emu_dir/emu_guest_alloc32.c" "$emu_dir/emu_hostobj32.c" "$emu_dir/emu_x11_layout.c" \
	"${hostlib_srcs[@]}" "${lowheap_ldflags[@]}" -ldl
covered_ctest+=(mldr_emu_hostlib32_callbacks)

# a pointer of a host library's own struct that points at nothing mapped, converted for an i386 and a ppc32 guest
run_test mldr_emu_hostlib32_indeterminate_ptr_test "$cc" "${mldr_cflags[@]}" "$root/tests/mldr/emu_hostlib32_indeterminate_ptr.c" \
	"$emu_dir/emu_x11_thunks.c" "$emu_dir/emu_dlsym32.c" "$emu_dir/emu_dlsym32_sigs.c" "$emu_dir/emu_dlsym32_gl_sigs.c" \
	"$emu_dir/emu_guest_alloc32.c" "$emu_dir/emu_hostobj32.c" "$emu_dir/emu_x11_layout.c" \
	"$emu_dir/emu_aapcs64_invoke.S" "${hostlib_srcs[@]}" "${lowheap_ldflags[@]}" -ldl -lm
covered_ctest+=(mldr_emu_hostlib32_indeterminate_ptr)

# an array whose length only the library knows, and a buffer lent to a callback, with memory after them that goes
run_test mldr_emu_hostlib32_open_array_test "$cc" "${mldr_cflags[@]}" "$root/tests/mldr/emu_hostlib32_open_array.c" \
	"$emu_dir/emu_x11_thunks.c" "$emu_dir/emu_dlsym32.c" "$emu_dir/emu_dlsym32_sigs.c" "$emu_dir/emu_dlsym32_gl_sigs.c" \
	"$emu_dir/emu_guest_alloc32.c" "$emu_dir/emu_hostobj32.c" "$emu_dir/emu_x11_layout.c" \
	"$emu_dir/emu_aapcs64_invoke.S" "${hostlib_srcs[@]}" "${lowheap_ldflags[@]}" -ldl -lm
covered_ctest+=(mldr_emu_hostlib32_open_array)

# a string of a file that a host library has mapped above 4 GiB, with the host heap below it
run_test mldr_emu_hostlib32_mapped_string_test "$cc" "${mldr_cflags[@]}" "$root/tests/mldr/emu_hostlib32_mapped_string.c" \
	"$emu_dir/emu_x11_thunks.c" "$emu_dir/emu_dlsym32.c" "$emu_dir/emu_dlsym32_sigs.c" "$emu_dir/emu_dlsym32_gl_sigs.c" \
	"$emu_dir/emu_guest_alloc32.c" "$emu_dir/emu_hostobj32.c" "$emu_dir/emu_x11_layout.c" \
	"$emu_dir/emu_aapcs64_invoke.S" "${hostlib_srcs[@]}" "${lowheap_ldflags[@]}" -ldl -lm
covered_ctest+=(mldr_emu_hostlib32_mapped_string)

# Wayland and xkbcommon opaque handles above 4 GiB with lowheap32 disabled
if "$cc" "${mldr_cflags[@]}" -shared -DMOCK_WL_LIB=1 -o "$out/libmldr_mock_wl.so" "$root/tests/mldr/emu_hostlib32_wayland_handles.c" > "$out/mldr_mock_wl.log" 2>&1; then
	run_test mldr_emu_hostlib32_wayland_handles_test "$cc" "${mldr_cflags[@]}" "$root/tests/mldr/emu_hostlib32_wayland_handles.c" \
		"$emu_dir/emu_x11_thunks.c" "$emu_dir/emu_dlsym32.c" "$emu_dir/emu_dlsym32_sigs.c" "$emu_dir/emu_dlsym32_gl_sigs.c" \
		"$emu_dir/emu_guest_alloc32.c" "$emu_dir/emu_hostobj32.c" "$emu_dir/emu_x11_layout.c" \
		"$emu_dir/emu_aapcs64_invoke.S" "${hostlib_srcs[@]}" "${lowheap_ldflags[@]}" \
		"-Wl,-rpath,$out" "$out/libmldr_mock_wl.so" -ldl -lm
else
	cat "$out/mldr_mock_wl.log"
	guard_fail "mldr_mock_wl (build)"
fi
covered_ctest+=(mldr_emu_hostlib32_wayland_handles)
# XIQueryDevice polymorphic XIAnyClassInfo* and EMU_HL_F_SAME host-heap pointers above 4 GiB with lowheap32 disabled
run_test mldr_emu_hostlib32_xi_classes_test "$cc" "${mldr_cflags[@]}" "$root/tests/mldr/emu_hostlib32_xi_classes.c" \
	"$emu_dir/emu_x11_thunks.c" "$emu_dir/emu_dlsym32.c" "$emu_dir/emu_dlsym32_sigs.c" "$emu_dir/emu_dlsym32_gl_sigs.c" \
	"$emu_dir/emu_guest_alloc32.c" "$emu_dir/emu_hostobj32.c" "$emu_dir/emu_x11_layout.c" \
	"$emu_dir/emu_aapcs64_invoke.S" "${hostlib_srcs[@]}" "${lowheap_ldflags[@]}" -ldl -lm
covered_ctest+=(mldr_emu_hostlib32_xi_classes)

# the host functions of the signature table a big-endian guest may call (string arguments) and may not (other pointers)
run_test mldr_emu_dlsym32_string_args_test "$cc" "${mldr_cflags[@]}" "$root/tests/mldr/emu_dlsym32_string_args.c" \
	"$emu_dir/emu_x11_thunks.c" "$emu_dir/emu_dlsym32.c" "$emu_dir/emu_dlsym32_sigs.c" "$emu_dir/emu_dlsym32_gl_sigs.c" \
	"$emu_dir/emu_guest_alloc32.c" "$emu_dir/emu_hostobj32.c" "$emu_dir/emu_x11_layout.c" \
	"$emu_dir/emu_aapcs64_invoke.S" "${hostlib_srcs[@]}" "${lowheap_ldflags[@]}" -ldl -lm
covered_ctest+=(mldr_emu_dlsym32_string_args)

# the host heap below 4 GiB: replaces the C library's allocation functions
run_test mldr_emu_lowheap32_test "$cc" "${mldr_cflags[@]}" "$root/tests/mldr/lowheap32.c" "$emu_dir/emu_lowheap32.c" \
	"$emu_dir/emu_guest_alloc32.c" "${lowheap_ldflags[@]}" -ldl
covered_ctest+=(mldr_emu_lowheap32)

# fork() while another thread's low heap maps and unmaps memory
run_test mldr_emu_lowheap32_fork_test "$cc" "${mldr_cflags[@]}" "$root/tests/mldr/lowheap32_fork.c" "$emu_dir/emu_lowheap32.c" \
	"$emu_dir/emu_guest_alloc32.c" "${lowheap_ldflags[@]}" -ldl
covered_ctest+=(mldr_emu_lowheap32_fork)

# the same for a ppc guest: enabled for it and not for i386 under FEX, and the free_host_block elf call (elfcalls.c is
# included by the test; the darlingserver header it includes comes from a stub, as the submodule is not needed here)
run_test mldr_emu_lowheap32_ppc_test "$cc" "${mldr_cflags[@]}" "-I$root/tests/mldr/stub-include" \
	"$root/tests/mldr/lowheap32_ppc.c" "$emu_dir/emu_lowheap32.c" "$emu_dir/emu_guest_alloc32.c" \
	"$root/src/startup/mldr/elfcalls/dlopen_host.c" "${lowheap_ldflags[@]}" -ldl
covered_ctest+=(mldr_emu_lowheap32_ppc)

# the generated host-library descriptions against the host's headers, when they are installed (as in CMake)
covered_ctest+=(mldr_emu_hostlib_layout)
if pkg_cflags=$(pkg-config --cflags freetype2 fontconfig libpng libtiff-4 2> /dev/null) &&
	printf '#include <stdio.h>\n#include <jpeglib.h>\n#include <gif_lib.h>\n' | "$cc" -E -x c - > /dev/null 2>&1; then
	# shellcheck disable=SC2206 # pkg-config prints space-separated flags
	pkg_cflags_arr=($pkg_cflags)
	# the X11 libraries' structs too, when their headers are there
	if x11_cflags=$(pkg-config --cflags x11 xrandr xi xcursor xext 2> /dev/null); then
		# shellcheck disable=SC2206 # pkg-config prints space-separated flags
		pkg_cflags_arr+=(-DMLDR_TEST_X11=1 $x11_cflags)
	fi
	# and libdbus's
	if dbus_cflags=$(pkg-config --cflags dbus-1 2> /dev/null); then
		# shellcheck disable=SC2206 # pkg-config prints space-separated flags
		pkg_cflags_arr+=(-DMLDR_TEST_DBUS=1 $dbus_cflags)
	fi
	run_test mldr_emu_hostlib_layout_test "$cc" "${mldr_cflags[@]}" "${pkg_cflags_arr[@]}" "$root/tests/mldr/hostlib_layout.c" \
		"$emu_dir/emu_hostlib.c" "$emu_dir/emu_hostlib_x11.c" "$emu_dir"/hostlib/gen/*.c
else
	echo "== mldr_emu_hostlib_layout_test: SKIP (needs the FreeType, fontconfig, libpng, libjpeg, giflib and libtiff headers)"
	skipped=$((skipped + 1))
fi

# the i386 and host field layouts of Display, Screen and XVisualInfo: the converters, then the clang probe of the real X11 headers
run_test mldr_emu_x11_layout_test "$cc" "${mldr_cflags[@]}" "$root/tests/mldr/emu_x11_layout.c" "$emu_dir/emu_x11_layout.c"
covered_ctest+=(mldr_emu_x11_layout)
echo "== mldr_emu_x11_layout_probe"
"$root/tests/mldr/emu-x11-layout-probe.sh" > "$out/mldr_emu_x11_layout_probe.log" 2>&1
case $? in
0) passed=$((passed + 1)) ;;
77) cat "$out/mldr_emu_x11_layout_probe.log"; skipped=$((skipped + 1)) ;;
*) cat "$out/mldr_emu_x11_layout_probe.log"; echo "FAIL mldr_emu_x11_layout_probe"; failed+=(mldr_emu_x11_layout_probe) ;;
esac
covered_ctest+=(mldr_emu_x11_layout_probe)

run_test mldr_thread_stack_test "$cc" "${mldr_cflags[@]}" "-I$root/src/startup/mldr/elfcalls" \
	"$root/tests/mldr/thread_stack.c" "$root/src/startup/mldr/elfcalls/thread_stack.c" "$emu_dir/emu_guest_alloc32.c"
covered_ctest+=(mldr_thread_stack)

# the i386 loader path: loader.c and stack.c on an i386 Mach-O, with the guest allocator and the commpage; stack.c reads
# darling-config.h, which CMake generates
mkdir -p "$out/include"
printf '#define SYSTEM_ROOT "/Volumes/SystemRoot"\n' > "$out/include/darling-config.h"
run_test mldr_i386_loader_test "$cc" "${mldr_cflags[@]}" "-I$out/include" "-I$root/tests/mldr" \
	"$root/tests/mldr/i386_loader.c" "$root/src/startup/mldr/exec_policy.c" "$root/src/startup/mldr/commpage.c" \
	"$root/src/startup/mldr/dylinker_path.c" "$root/src/startup/mldr/fat_slice.c" \
	"$emu_dir/emu_space32.c" "$emu_dir/emu_guest_alloc32.c" "$emu_dir/emu_elfcalls32.c" "$emu_dir/emu_hostobj32.c" \
	"$root/src/startup/mldr/macho_swap.c" "$emu_dir/ppc/emu_ppc_commpage.c" "$emu_dir/ppc/emu_ppc_model.c"
covered_ctest+=(mldr_i386_loader)

# emu_engine.cpp is C++; the C sources are compiled by the C compiler first
mkdir -p "$out/emu_backend_paths_obj"
: > "$out/emu_backend_paths_obj.log"
emu_backend_paths_objs=()
emu_backend_paths_ok=1
for src in "$root/tests/mldr/emu_backend_paths.c" "$emu_dir/emu_elfcalls.c" "$emu_dir/emu_syscall.c" "$emu_dir/emu_guest_common.c" "$emu_dir/emu_guest_alloc32.c"; do
	obj=$out/emu_backend_paths_obj/$(basename "$src").o
	"$cc" "${mldr_cflags[@]}" -c -o "$obj" "$src" >> "$out/emu_backend_paths_obj.log" 2>&1 || emu_backend_paths_ok=0
	emu_backend_paths_objs+=("$obj")
done
obj=$out/emu_backend_paths_obj/emu_engine.cpp.o
"$cxx" -std=c++17 -g -O2 -fPIC -D_GNU_SOURCE -DMLDR_BUILD -DINSTALL_PREFIX='"/usr"' -pthread \
	"-I$root/src/startup" "-I$root/src/startup/mldr" "-I$root/src/startup/mldr/include" -c -o "$obj" "$emu_dir/emu_engine.cpp" \
	>> "$out/emu_backend_paths_obj.log" 2>&1 || emu_backend_paths_ok=0
emu_backend_paths_objs+=("$obj")
if [ $emu_backend_paths_ok = 1 ]; then
	run_test mldr_emu_backend_paths_test "$cxx" -pthread "${emu_backend_paths_objs[@]}" -ldl
else
	echo "== mldr_emu_backend_paths_test"
	cat "$out/emu_backend_paths_obj.log"
	echo "FAIL mldr_emu_backend_paths_test (build)"
	failed+=(mldr_emu_backend_paths_test)
fi

# the engine's i386 entry, against two fake shims (with and without the 32-bit entry point); the objects built
# above for the paths test are reused, minus the test itself
covered_ctest+=(mldr_emu_run32)
fake_dir=$out/fake_shims
mkdir -p "$fake_dir"
if [ $emu_backend_paths_ok = 1 ] &&
	"$cc" "${mldr_cflags[@]}" -shared -DFAKE_RUN32 -o "$fake_dir/fake_shim32.so" "$root/tests/mldr/emu_fake_backend.c" &&
	"$cc" "${mldr_cflags[@]}" -shared -o "$fake_dir/fake_shim.so" "$root/tests/mldr/emu_fake_backend.c" &&
	"$cc" "${mldr_cflags[@]}" -c -o "$out/emu_main32.o" "$emu_dir/emu_main32.c" &&
	"$cc" "${mldr_cflags[@]}" -c -o "$out/emu_run32.o" "$root/tests/mldr/emu_run32.c"; then
	EMU_FAKE_BACKEND_DIR=$fake_dir run_test mldr_emu_run32_test "$cxx" -pthread "$out/emu_run32.o" \
		"$out/emu_main32.o" "${emu_backend_paths_objs[@]:1}" -ldl
else
	echo "== mldr_emu_run32_test"
	echo "FAIL mldr_emu_run32_test (build)"
	failed+=(mldr_emu_run32_test)
fi

# the i386 syscall dispatcher against the host kernel, on guest memory below 4 GiB (reuses the objects built above)
covered_ctest+=(mldr_emu_syscall32)
mkdir -p "$out/syscall32_obj"
syscall32_objs=()
syscall32_ok=$emu_backend_paths_ok
for src in "$root/tests/mldr/emu_syscall32.c" "$emu_dir/emu_syscall32.c" "$emu_dir/emu_abi32.c" \
	"$emu_dir/emu_aapcs64_invoke.S" "$emu_dir/emu_dlsym32.c" "$emu_dir/emu_dlsym32_sigs.c" "$emu_dir/emu_dlsym32_gl_sigs.c" \
	"$emu_dir/emu_x11_thunks.c" "$emu_dir/emu_x11_layout.c" "$emu_dir/emu_elfcalls32.c" "$emu_dir/emu_hostobj32.c" \
	"${hostlib_srcs[@]}"; do
	obj=$out/syscall32_obj/$(echo "${src#"$root"/}" | tr / _).o
	"$cc" "${mldr_cflags[@]}" -c -o "$obj" "$src" > "$out/syscall32_obj.log" 2>&1 || { cat "$out/syscall32_obj.log"; syscall32_ok=0; }
	syscall32_objs+=("$obj")
done
if [ $syscall32_ok = 1 ]; then
	run_test mldr_emu_syscall32_test "$cxx" -pthread "${syscall32_objs[@]}" "${emu_backend_paths_objs[@]:1}" \
		"${lowheap_ldflags[@]}" -ldl -lm
else
	echo "FAIL mldr_emu_syscall32_test (build)"
	failed+=(mldr_emu_syscall32_test)
fi

# the commpage of a PowerPC process: plain C, needs no backend
run_test mldr_ppc_commpage_test "$cc" "${mldr_cflags[@]}" "$root/tests/mldr/ppc_commpage.c" \
	"$emu_dir/ppc/emu_ppc_commpage.c" "$emu_dir/ppc/emu_ppc_model.c" "$emu_dir/emu_guest_alloc32.c"
covered_ctest+=(mldr_ppc_commpage 'mldr_ppc_commpage_${cpu}')
for cpu in G3 G4; do
	DARLING_PPC_CPU=$cpu run_test mldr_ppc_commpage_${cpu}_test "$cc" "${mldr_cflags[@]}" "$root/tests/mldr/ppc_commpage.c" \
		"$emu_dir/ppc/emu_ppc_commpage.c" "$emu_dir/ppc/emu_ppc_model.c" "$emu_dir/emu_guest_alloc32.c"
done

# the processor of a PowerPC process
run_test mldr_ppc_model_test "$cc" "${mldr_cflags[@]}" "$root/tests/mldr/ppc_model.c" "$emu_dir/ppc/emu_ppc_model.c"
covered_ctest+=(mldr_ppc_model)

# the PowerPC backend, libdarling-ppc.so: the dolphin-ppc cores and emu/ppc/backend/darling_ppc.cpp. The sources are the
# ones dolphin-ppc's CMakeLists.txt builds for aarch64: DOLPHIN_PPC_SOURCES and the list its aarch64 branch adds (the JIT,
# once the checkout has it), so a source added there cannot be missing here.
dolphin_ppc_dir=${DOLPHIN_PPC_DIR:-$root/src/external/dolphin-ppc}
dolphin_ppc_srcs=()
if [ -f "$dolphin_ppc_dir/CMakeLists.txt" ]; then
	mapfile -t dolphin_ppc_srcs < <(awk '
		/set\(DOLPHIN_PPC_SOURCES/ {listed = 1}
		/^\)/ {listed = 0}
		/elseif.*CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64/ && !seen {listed = 1; seen = 1}
		/^else\(\)/ {listed = 0}
		listed && match($0, /Source\/[A-Za-z0-9_\/]*\.cpp/) {print substr($0, RSTART, RLENGTH)}' "$dolphin_ppc_dir/CMakeLists.txt")
fi
covered_ctest+=(mldr_ppc_backend mldr_ppc_backend_interpreter mldr_ppc_backend_cached mldr_ppc_backend_jit 'mldr_ppc_native_copy_${core}' mldr_ppc_align mldr_ppc_power 'mldr_ppc_lowmem_${core}')
if [ -f "$dolphin_ppc_dir/CMakeLists.txt" ]; then
	echo "== building dolphin-ppc from $dolphin_ppc_dir"
	ppc_obj=$out/ppc_backend_obj
	mkdir -p "$ppc_obj"
	ppc_ok=1
	ppc_objs=()
	# -ffp-contract=off: a guest fmul and fadd each round, so the compiler must not fuse them; _M_ARM_64 is dolphin-ppc's
	# name for the host architecture
	for src in "${dolphin_ppc_srcs[@]/#/$dolphin_ppc_dir/}" "$emu_dir/ppc/backend/darling_ppc.cpp"; do
		obj=$ppc_obj/$(echo "${src#"$dolphin_ppc_dir"/}" | tr / _).o
		"$cxx" -std=c++23 -g -O2 -fPIC -fvisibility=hidden -fvisibility-inlines-hidden -ffp-contract=off \
			-D_M_ARM_64=1 "-I$dolphin_ppc_dir/Source/Core" -c -o "$obj" "$src" > "$ppc_obj.log" 2>&1 || { cat "$ppc_obj.log"; ppc_ok=0; }
		ppc_objs+=("$obj")
	done
	if [ $ppc_ok = 1 ] && "$cxx" -shared -Wl,--no-undefined -o "$out/libdarling-ppc.so" "${ppc_objs[@]}" -lfmt -pthread > "$ppc_obj.log" 2>&1; then
		# the default core, then each one DARLING_PPC_CORE names; the JIT only when the checkout has it
		ppc_cores=(interpreter cached)
		case " ${dolphin_ppc_srcs[*]} " in
		*/JitArm64/Jit.cpp\ *) ppc_cores+=(jit) ;;
		*) echo "== mldr_ppc_backend_jit_test: SKIP (no JIT in $dolphin_ppc_dir)"; skipped=$((skipped + 1)) ;;
		esac
		LD_LIBRARY_PATH=$out run_test mldr_ppc_backend_test "$cc" "${mldr_cflags[@]}" "$root/tests/mldr/ppc_backend.c" "-L$out" -ldarling-ppc
		for core in "${ppc_cores[@]}"; do
			DARLING_PPC_INTERPRETED_HITS=0 DARLING_PPC_CORE=$core LD_LIBRARY_PATH=$out run_test "mldr_ppc_backend_${core}_test" "$cc" "${mldr_cflags[@]}" \
				"$root/tests/mldr/ppc_backend.c" "-L$out" -ldarling-ppc
		done
		# the native copy and compare calls, with their guest code compiled for ppc32, on each core
		if "$cc" --target=powerpc-linux-gnu -mcpu=750 -O2 -ffreestanding -fno-builtin -fno-pic -Wall \
			"-I$root/src/frameworks/CoreServices/src/CarbonCore" -c -o "$out/ppc_native_copy_guest.o" \
			"$root/tests/mldr/ppc_native_copy_guest.c"; then
			for core in "${ppc_cores[@]}"; do
				echo "== mldr_ppc_native_copy_${core}_test"
				if "$cc" "${mldr_cflags[@]}" "$root/tests/mldr/ppc_native_copy.c" "-L$out" -ldarling-ppc \
					-o "$out/ppc_native_copy_test"; then
					if DARLING_PPC_CORE=$core LD_LIBRARY_PATH=$out "$out/ppc_native_copy_test" "$out/ppc_native_copy_guest.o"; then
						passed=$((passed + 1))
					else
						echo "FAIL mldr_ppc_native_copy_${core}_test (run)"
						failed+=("mldr_ppc_native_copy_${core}_test")
					fi
				else
					echo "FAIL mldr_ppc_native_copy_${core}_test (build)"
					failed+=("mldr_ppc_native_copy_${core}_test")
				fi
			done
		else
			echo "FAIL mldr_ppc_native_copy_test (guest build)"
			failed+=(mldr_ppc_native_copy_test)
		fi
		# misaligned floating-point and multiple-word accesses: the test links emu_ppc_align.c against the same backend
		LD_LIBRARY_PATH=$out run_test mldr_ppc_align_test "$cc" "${mldr_cflags[@]}" "$root/tests/mldr/ppc_align.c" \
			"$emu_dir/ppc/emu_ppc_align.c" "-L$out" -ldarling-ppc -lm
		# the POWER instructions of the PowerPC 601: the backend raises the illegal-instruction exception, and
		# emu_ppc_power.c carries the instruction out
		LD_LIBRARY_PATH=$out run_test mldr_ppc_power_test "$cc" "${mldr_cflags[@]}" "$root/tests/mldr/ppc_power.c" \
			"$emu_dir/ppc/emu_ppc_power.c" "-L$out" -ldarling-ppc -lm
		# the low-memory window of a classic process, on each core
		for core in "${ppc_cores[@]}"; do
			DARLING_PPC_CORE=$core LD_LIBRARY_PATH=$out run_test "mldr_ppc_lowmem_${core}_test" "$cc" "${mldr_cflags[@]}" \
				"$root/tests/mldr/ppc_lowmem.c" "$emu_dir/ppc/emu_ppc_lowmem.c" "-L$out" -ldarling-ppc
		done
	else
		cat "$ppc_obj.log"
		echo "FAIL mldr_ppc_backend_test (build)"
		failed+=(mldr_ppc_backend_test)
	fi
elif [ -n "${DOLPHIN_PPC_DIR:-}" ]; then
	echo "== mldr_ppc_backend_test"
	guard_fail "DOLPHIN_PPC_DIR=$DOLPHIN_PPC_DIR has no CMakeLists.txt"
else
	echo "== mldr_ppc_backend_test: SKIP ($dolphin_ppc_dir is empty: git submodule update --init src/external/dolphin-ppc, or set DOLPHIN_PPC_DIR)"
	skipped=$((skipped + 1))
fi

# the x86_64 signal frame layout of the FEXCore shim: needs FEX's source tree (headers only)
covered_ctest+=(mldr_fex_sigframe_layout)
if [ -n "${FEXCORE_SOURCE_DIR:-}" ]; then
	run_test mldr_fex_sigframe_layout_test "$cxx" -std=gnu++20 -g -O2 "-I$root/src/startup/mldr" \
		"-I$FEXCORE_SOURCE_DIR/Source" "-I$FEXCORE_SOURCE_DIR/FEXCore/include" "$root/tests/mldr/fex_sigframe_layout.cpp"
else
	echo "== mldr_fex_sigframe_layout_test: skipped (set FEXCORE_SOURCE_DIR to a FEX source tree to run it)"
fi

# the guest programs through a built shim (mldr_emu_guest in the WITH_FEXCORE block of CMake; needs a 4 KiB-page host).
# A SKIP (exit 77) names its reason in the last line of the log. Whoever sets EMU_REQUIRE_GUEST=1 wants it to fail.
covered_ctest+=(mldr_emu_guest)
if [ -n "${EMU_BACKEND_LIB:-}" ]; then
	echo "== mldr_emu_guest"
	"$root/tests/mldr/run-emu-guest-tests.sh" "$EMU_BACKEND_LIB" > "$out/mldr_emu_guest.log" 2>&1
	case $? in
	0) passed=$((passed + 1)); tail -3 "$out/mldr_emu_guest.log" ;;
	77)
		tail -1 "$out/mldr_emu_guest.log"
		if [ "${EMU_REQUIRE_GUEST:-}" = 1 ]; then failed+=(mldr_emu_guest); else skipped=$((skipped + 1)); fi
		;;
	*) cat "$out/mldr_emu_guest.log"; echo "FAIL mldr_emu_guest"; failed+=(mldr_emu_guest) ;;
	esac
else
	echo "== mldr_emu_guest: skipped (set EMU_BACKEND_LIB to a built libdarling-fexcore.so to run it)"
	if [ "${EMU_REQUIRE_GUEST:-}" = 1 ]; then failed+=(mldr_emu_guest); fi
fi

# the pty forwarding of the launcher (needs python3 and a pty)
echo "== launcher_shell_loop_test"
if timeout -k 10 300 python3 "$root/tests/launcher/shell-loop.py" "$root/src/startup/darling.c" --cc "$cc" \
	> "$out/launcher_shell_loop.log" 2>&1; then
	passed=$((passed + 1))
else
	cat "$out/launcher_shell_loop.log"
	echo "FAIL launcher_shell_loop_test"
	failed+=(launcher_shell_loop_test)
fi

# the validation of tests/mldr/build-fexcore-shim.py (needs python3, not FEX)
echo "== build_fexcore_shim_check_test"
if "$root/tests/mldr/test-build-fexcore-shim.sh" > "$out/build_fexcore_shim_check.log" 2>&1; then
	passed=$((passed + 1))
else
	cat "$out/build_fexcore_shim_check.log"
	echo "FAIL build_fexcore_shim_check_test"
	failed+=(build_fexcore_shim_check_test)
fi

# launcher tests: test source, then the launcher sources it checks (src/startup)
launcher_test() {
	local name=$1 test_src=$2
	shift 2
	local srcs=()
	for s in "$@"; do srcs+=("$root/src/startup/$s"); done
	run_test "launcher_${name}_test" "$cc" "${cflags[@]}" "$root/tests/launcher/$test_src" "${srcs[@]}"
	covered+=("tests/launcher/$test_src")
}
covered=()
launcher_test ids ids.c launcher-ids.c
launcher_test hostlink hostlink.c launcher-hostlink.c
launcher_test env env.c launcher-env.c
launcher_test locale locale.c launcher-locale.c
launcher_test timezone timezone.c launcher-timezone.c
launcher_test openargs openargs.c launcher-openargs.c
launcher_test pulse pulse.c launcher-pulse.c
launcher_test tmp tmp.c launcher-tmp.c
launcher_test prefix_links prefix-links.c launcher-tmp.c
launcher_test mode mode.c launcher-mode.c launcher-server.c
launcher_test rootless_ns rootless-ns.c launcher-server.c
launcher_test prefix prefix.c launcher-prefix.c
launcher_test muvm_trampoline muvm-trampoline.c muvm-trampoline.c
launcher_test server server.c launcher-server.c
launcher_test prefix_state prefix-state.c
launcher_test profile_prefix profile-prefix.c
launcher_test marker marker.c launcher-marker.c
launcher_test status status.c launcher-status.c launcher-mode.c
mkdir -p "$out/include"
sh "$root/tests/launcher/extract-fallback.sh" "$root/src/startup/darling.c" "$out/include/fallback.inc"
run_test launcher_fallback_test "$cc" "${cflags[@]}" "-I$out/include" "$root/tests/launcher/fallback.c" "$root/src/startup/launcher-mode.c"
covered+=(tests/launcher/fallback.c)

# launcher-path.c includes darling-config.h, which CMake's configure_file makes from
# src/include/darling-config.h.in; fill in the same values the package build does (prefix /usr)
mkdir -p "$out/include"
sed -e 's|\${CMAKE_INSTALL_PREFIX}|/usr|g' -e 's|\${CMAKE_INSTALL_LIBDIR}|lib|g' -e 's|@[A-Z_]*@||g' \
	-e 's|^#cmakedefine \(.*\)|/* #undef \1 */|' "$root/src/include/darling-config.h.in" > "$out/include/darling-config.h"
run_test launcher_path_test "$cc" "${cflags[@]}" "-I$out/include" "$root/tests/launcher/path.c" "$root/src/startup/launcher-path.c"
covered+=(tests/launcher/path.c)

# A test added to CMake must be added here too, or it would silently go unrun on arm64. The lists
# are read from CMake and an empty result is an error, so a moved or reworded file cannot make
# the guard pass vacuously. Not guarded: the compile flags, the mldr source lists, and that a name in covered_ctest has its
# run_test line.
launcher_cmake=$root/src/startup/CMakeLists.txt
mldr_cmake=$root/src/startup/mldr/CMakeLists.txt
registered_launcher=$(grep -o 'tests/launcher/[A-Za-z0-9_-]*\.c' "$launcher_cmake" 2> /dev/null | sort -u)
# Every add_test in src/startup/mldr/CMakeLists.txt, whatever condition guards it: a new one must be run above or named
# below. Not read: the CMake files of its subdirectories (emu/m68k, emu/arm64). Each must be written `add_test(NAME x`,
# one to a line; anything else is reported. POSIX awk only (gawk --posix).
not_run_here=(
	# host tests this script has no build recipe for yet
	mldr_socket_bitmap mldr_native_fork mldr_image_protection mldr_interpreter_path mldr_dylinker_path mldr_fat_slice mldr_exec_target
	mldr_emu_external mldr_apple_vector mldr_stack_strings mldr_commpage mldr_write_watch mldr_exec_policy
	# needs two probe libraries built beside it
	mldr_dlopen_host
	# need headers of a submodule, or generated ones
	mldr_layout_retry mldr_special_env mldr_macho_swap
	# x86_64 hosts only
	mldr_cpu_caps_x86 mldr_emu_compat32 mldr_emu_compat32_no_fsgsbase
	# need a built mldr or FEXCore shim
	mldr_sockpath_missing mldr_sockpath_empty mldr_sockpath_set mldr_emu_callbacks
)
registered_mldr=$(awk '/^[ \t]*#/ {next}
	{line = tolower($0); calls = gsub(/add_test[ \t]*\(/, "", line)}
	calls == 0 {next}
	calls == 1 && match($0, /add_test\(NAME [^ \t)]+/) {print substr($0, RSTART + 14, RLENGTH - 14); next}
	{print "unparsed-add_test-at-line-" NR}' "$mldr_cmake" 2> /dev/null | sort -u)
[ -n "$registered_launcher" ] || guard_fail "drift guard: no launcher tests found in $launcher_cmake"
[ -n "$registered_mldr" ] || guard_fail "drift guard: no mldr tests found in $mldr_cmake"
for registered in $registered_launcher; do
	case " ${covered[*]} " in
	*" $registered "*) ;;
	*) guard_fail "drift guard: $registered is built by src/startup/CMakeLists.txt but not by this script" ;;
	esac
done
for registered in $registered_mldr; do
	case " ${covered_ctest[*]} ${not_run_here[*]} " in
	*" $registered "*) ;;
	*) guard_fail "drift guard: ctest $registered is registered in src/startup/mldr/CMakeLists.txt but neither run by this script nor listed in not_run_here" ;;
	esac
done
for listed in "${covered_ctest[@]}" "${not_run_here[@]}"; do
	case " ${registered_mldr//$'\n'/ } " in
	*" $listed "*) ;;
	*) guard_fail "drift guard: $listed is listed here but not registered in src/startup/mldr/CMakeLists.txt" ;;
	esac
done
for excluded in "${not_run_here[@]}"; do
	case " ${covered_ctest[*]} " in
	*" $excluded "*) guard_fail "drift guard: $excluded is listed both as run and in not_run_here" ;;
	esac
done

# the dolphin-ppc sources are read from its CMakeLists.txt above; an empty list means the awk no longer matches it
if [ -f "$dolphin_ppc_dir/CMakeLists.txt" ] && [ ${#dolphin_ppc_srcs[@]} = 0 ]; then
	guard_fail "drift guard: no sources found for aarch64 in $dolphin_ppc_dir/CMakeLists.txt"
fi

echo
if [ ${#failed[@]} -gt 0 ]; then
	echo "${#failed[@]} failed, $passed passed, $skipped skipped. Failed:"
	printf '  %s\n' "${failed[@]}"
	exit 1
fi
echo "all $passed tests passed, $skipped skipped"
[ "$skipped" = 0 ] || echo "WARNING: $skipped test(s) skipped, see the SKIP lines above"

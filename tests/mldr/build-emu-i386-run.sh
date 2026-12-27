#!/usr/bin/env bash
# Builds, with plain clang, the harness tests/mldr/emu_i386_run.c (it links mldr's engine, the i386 syscall dispatcher
# and the guest allocator, but not FEX: FEXCore comes from libdarling-fexcore.so at run time) and the freestanding
# 32-bit guest tests/mldr/emu_i386_guest.c (needs lld to link i386 on an aarch64 host), and the x86_64 counterparts
# emu_x86_64_run.c and emu_x86_64_guest.c, which check that 64-bit guests still run.
#
#   tests/mldr/build-emu-i386-run.sh OUT_DIR
#
# Then, in a 4 KiB-page kernel (FEXCore refuses a 16 KiB host; a muvm guest will do), from a scratch directory:
#   DARLING_EMU_BACKEND=SHIM.so OUT_DIR/emu_i386_run OUT_DIR/emu_i386_guest
#   DARLING_EMU_BACKEND=SHIM.so OUT_DIR/emu_x86_64_run OUT_DIR/emu_x86_64_guest   (exits 5)
#   DARLING_EMU_BACKEND=SHIM.so OUT_DIR/emu_i386_macho_run OUT_DIR/emu_i386_macho_guest one two   (the Mach-O path)
# SHIM.so is the result of tests/mldr/build-fexcore-shim.py.
set -eu
out=${1:?usage: build-emu-i386-run.sh OUT_DIR}
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
cc=${CC:-clang}
cxx=${CXX:-clang++}
emu=$root/src/startup/mldr/emu
mkdir -p "$out/obj"

inc=(-I"$root/src/startup" -I"$root/src/startup/mldr" -I"$root/src/startup/mldr/include")
# the definitions an aarch64 build gives mldr (src/startup/CMakeLists.txt)
defs=(-D_GNU_SOURCE -DMLDR_BUILD -DINSTALL_PREFIX='"/usr"' -DDARLING_EMU=1 -DDARLING_EMU_GUEST_X86_64=1 -DDARLING_EMU_GUEST_I386=1)
objs=()
for src in "$root/tests/mldr/emu_i386_run.c" "$emu/emu_syscall.c" "$emu/emu_elfcalls.c" "$emu/emu_syscall32.c" \
	"$emu/emu_abi32.c" "$emu/emu_guest_alloc32.c" "$emu/emu_aapcs64_invoke.S" "$emu/emu_dlsym32.c" "$emu/emu_dlsym32_sigs.c" \
	"$emu/emu_dlsym32_gl_sigs.c" "$emu/emu_x11_thunks.c" "$emu/emu_x11_layout.c" "$emu/emu_elfcalls32.c" "$emu/emu_hostobj32.c" \
	"$emu/emu_guest_common.c" "$emu/emu_hostlib.c" "$emu/emu_hostlib_x11.c" "$emu"/hostlib/gen/*.c "$emu/emu_hostlib32.c" \
	"$emu/emu_hostlib32_thunks.c" "$emu/emu_hostlib32_x11.c" "$emu/emu_hostlib32_dbus.c" "$emu/emu_hostlib32_wayland.c" "$emu/emu_hostlib32_pulse.c" "$emu/emu_hostlib32_ffmpeg.c" "$emu/emu_hostlib32_aarch64.S" "$emu/emu_lowheap32.c"; do
	obj=$out/obj/$(basename "$src").o
	"$cc" -std=gnu11 -g -O2 -fPIC "${defs[@]}" -pthread "${inc[@]}" -c "$src" -o "$obj"
	objs+=("$obj")
done
"$cxx" -std=c++17 -g -O2 -fPIC "${defs[@]}" -pthread "${inc[@]}" -c "$emu/emu_engine.cpp" -o "$out/obj/emu_engine.cpp.o"
# the host heap below 4 GiB replaces the C library's malloc family, as in mldr (emu/emu_lowheap32.h)
lowheap=(-Wl,--dynamic-list="$emu/lowheap.dynlist")
"$cxx" -pthread "${objs[@]}" "$out/obj/emu_engine.cpp.o" "${lowheap[@]}" -ldl -o "$out/emu_i386_run"

"$cc" --target=i386-linux-gnu -m32 -static -nostdlib -ffreestanding -fno-pic -fno-stack-protector -fno-builtin \
	-O1 -fuse-ld=lld -o "$out/emu_i386_guest" "$root/tests/mldr/emu_i386_guest.c"
"$cc" -std=gnu11 -g -O2 -fPIC "${defs[@]}" -pthread "${inc[@]}" -c "$root/tests/mldr/emu_x86_64_run.c" -o "$out/obj/emu_x86_64_run.c.o"
"$cxx" -pthread "$out/obj/emu_x86_64_run.c.o" "$out/obj/emu_syscall.c.o" "$out/obj/emu_elfcalls.c.o" \
	"$out/obj/emu_guest_alloc32.c.o" "$out/obj/emu_guest_common.c.o" "$out/obj/emu_engine.cpp.o" -ldl -o "$out/emu_x86_64_run"
"$cc" --target=x86_64-linux-gnu -static -nostdlib -ffreestanding -fno-pic -fno-stack-protector -fno-builtin -O1 -fuse-ld=lld \
	-o "$out/emu_x86_64_guest" "$root/tests/mldr/emu_x86_64_guest.c"

# The i386 Mach-O path: mldr's loader and stack code (loader.c, stack.c, as mldr.c includes them) around the same engine,
# and a freestanding guest wrapped into a Mach-O executable. stack.c reads darling-config.h, which CMake generates.
mkdir -p "$out/include"
printf '#define SYSTEM_ROOT "/Volumes/SystemRoot"\n' > "$out/include/darling-config.h"
macho_objs=()
for src in "$root/tests/mldr/emu_i386_macho_run.c" "$root/src/startup/mldr/exec_policy.c" "$root/src/startup/mldr/commpage.c" \
	"$emu/emu_space32.c" "$emu/emu_main32.c" "$root/src/startup/mldr/macho_swap.c" \
	"$root/src/startup/mldr/dylinker_path.c" "$root/src/startup/mldr/fat_slice.c"; do
	obj=$out/obj/$(basename "$src").o
	"$cc" -std=gnu11 -g -O2 -fPIC "${defs[@]}" -pthread "${inc[@]}" -I"$out/include" -c "$src" -o "$obj"
	macho_objs+=("$obj")
done
"$cxx" -pthread "${macho_objs[@]}" "${objs[@]:1}" "$out/obj/emu_engine.cpp.o" "${lowheap[@]}" -ldl -lm \
	-o "$out/emu_i386_macho_run"
"$cc" --target=i386-linux-gnu -m32 -static -nostdlib -ffreestanding -fno-pic -fno-stack-protector -fno-builtin \
	-O1 -fuse-ld=lld -Wl,--image-base=0x400000 -I"$root/src/startup/mldr" -o "$out/emu_i386_macho_guest.elf" "$root/tests/mldr/emu_i386_macho_guest.c"
python3 -I "$root/tests/mldr/make-i386-macho.py" "$out/emu_i386_macho_guest.elf" "$out/emu_i386_macho_guest"
echo "built the i386 and x86_64 harnesses and guests in $out"

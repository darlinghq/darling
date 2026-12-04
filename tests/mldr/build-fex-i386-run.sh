#!/usr/bin/env bash
# Builds, with plain clang, the harness tests/mldr/fex_i386_run.c (it links mldr's engine, the i386 syscall dispatcher
# and the guest allocator, but not FEX: FEXCore comes from libdarling-fexcore.so at run time) and the freestanding
# 32-bit guest tests/mldr/fex_i386_guest.c (needs lld to link i386 on an aarch64 host), and the x86_64 counterparts
# fex_x86_64_run.c and fex_x86_64_guest.c, which check that 64-bit guests still run.
#
#   tests/mldr/build-fex-i386-run.sh OUT_DIR
#
# Then, in a 4 KiB-page kernel (FEXCore refuses a 16 KiB host; a muvm guest will do), from a scratch directory:
#   DARLING_FEXCORE_LIB=SHIM.so OUT_DIR/fex_i386_run OUT_DIR/fex_i386_guest
#   DARLING_FEXCORE_LIB=SHIM.so OUT_DIR/fex_x86_64_run OUT_DIR/fex_x86_64_guest   (exits 5)
#   DARLING_FEXCORE_LIB=SHIM.so OUT_DIR/fex_i386_macho_run OUT_DIR/fex_i386_macho_guest one two   (the Mach-O path)
# SHIM.so is the result of tests/mldr/build-fexcore-shim.py.
set -eu
out=${1:?usage: build-fex-i386-run.sh OUT_DIR}
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
cc=${CC:-clang}
cxx=${CXX:-clang++}
fex=$root/src/startup/mldr/fex
mkdir -p "$out/obj"

inc=(-I"$root/src/startup" -I"$root/src/startup/mldr" -I"$root/src/startup/mldr/include")
defs=(-D_GNU_SOURCE -DMLDR_BUILD -DINSTALL_PREFIX='"/usr"')
objs=()
for src in "$root/tests/mldr/fex_i386_run.c" "$fex/fex_syscall.c" "$fex/fex_elfcalls.c" "$fex/fex_syscall32.c" \
	"$fex/fex_abi32.c" "$fex/fex_guest_alloc32.c" "$fex/fex_aapcs64_invoke.S" "$fex/fex_dlsym32.c" "$fex/fex_dlsym32_sigs.c" \
	"$fex/fex_dlsym32_gl_sigs.c" "$fex/fex_elfcalls32.c"; do
	obj=$out/obj/$(basename "$src").o
	"$cc" -std=gnu11 -g -O2 -fPIC "${defs[@]}" -pthread "${inc[@]}" -c "$src" -o "$obj"
	objs+=("$obj")
done
"$cxx" -std=c++17 -g -O2 -fPIC "${defs[@]}" -pthread "${inc[@]}" -c "$fex/fex_engine.cpp" -o "$out/obj/fex_engine.cpp.o"
"$cxx" -pthread "${objs[@]}" "$out/obj/fex_engine.cpp.o" -ldl -o "$out/fex_i386_run"

"$cc" --target=i386-linux-gnu -m32 -static -nostdlib -ffreestanding -fno-pic -fno-stack-protector -fno-builtin \
	-O1 -fuse-ld=lld -o "$out/fex_i386_guest" "$root/tests/mldr/fex_i386_guest.c"
"$cc" -std=gnu11 -g -O2 -fPIC "${defs[@]}" -pthread "${inc[@]}" -c "$root/tests/mldr/fex_x86_64_run.c" -o "$out/obj/fex_x86_64_run.c.o"
"$cxx" -pthread "$out/obj/fex_x86_64_run.c.o" "$out/obj/fex_syscall.c.o" "$out/obj/fex_elfcalls.c.o" \
	"$out/obj/fex_guest_alloc32.c.o" "$out/obj/fex_engine.cpp.o" -ldl -o "$out/fex_x86_64_run"
"$cc" --target=x86_64-linux-gnu -static -nostdlib -ffreestanding -fno-pic -fno-stack-protector -fno-builtin -O1 -fuse-ld=lld \
	-o "$out/fex_x86_64_guest" "$root/tests/mldr/fex_x86_64_guest.c"

# The i386 Mach-O path: mldr's loader and stack code (loader.c, stack.c, as mldr.c includes them) around the same engine,
# and a freestanding guest wrapped into a Mach-O executable. stack.c reads darling-config.h, which CMake generates.
mkdir -p "$out/include"
printf '#define SYSTEM_ROOT "/Volumes/SystemRoot"\n' > "$out/include/darling-config.h"
macho_objs=()
for src in "$root/tests/mldr/fex_i386_macho_run.c" "$root/src/startup/mldr/exec_policy.c" "$root/src/startup/mldr/commpage.c" \
	"$fex/fex_space32.c" "$fex/fex_main32.c"; do
	obj=$out/obj/$(basename "$src").o
	"$cc" -std=gnu11 -g -O2 -fPIC "${defs[@]}" -pthread "${inc[@]}" -I"$out/include" -c "$src" -o "$obj"
	macho_objs+=("$obj")
done
"$cxx" -pthread "${macho_objs[@]}" "${objs[@]:1}" "$out/obj/fex_engine.cpp.o" -ldl -lm -o "$out/fex_i386_macho_run"
"$cc" --target=i386-linux-gnu -m32 -static -nostdlib -ffreestanding -fno-pic -fno-stack-protector -fno-builtin \
	-O1 -fuse-ld=lld -Wl,--image-base=0x400000 -I"$root/src/startup/mldr" -o "$out/fex_i386_macho_guest.elf" "$root/tests/mldr/fex_i386_macho_guest.c"
python3 -I "$root/tests/mldr/make-i386-macho.py" "$out/fex_i386_macho_guest.elf" "$out/fex_i386_macho_guest"
echo "built the i386 and x86_64 harnesses and guests in $out"

#!/bin/sh
# Takes the commpage constants from an xnu tree's headers, compiled for Darwin arm64, x86_64 and i386 with clang, and
# runs mldr's commpage writers against them. The emulator's arm64 writer runs on both hosts. On x86_64 the writer
# also runs for x86_64 and i386 guests; on aarch64 the arm64 writer and the emulated x86_64 and i386 ones do.
#
#   tests/mldr/run-commpage-layout-test.sh [XNU_DIR]
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
xnu=$(cd "${1:-$root/src/external/xnu}" && pwd)
cc=${CC:-clang}
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT

mkdir -p "$out/stub/mach" "$out/stub/sys" "$out/probe/sys"
# only for the probe: a Darwin target does not find the host's copy everywhere, and the host's own programs need theirs
: > "$out/probe/sys/cdefs.h"
echo 'typedef unsigned long vm_address_t;' > "$out/stub/mach/vm_types.h"
cp "$xnu/bsd/sys/commpage.h" "$out/stub/sys/commpage.h"
for arch in arm64 x86_64 i386; do
	upper=$(echo "$arch" | tr a-z A-Z)
	"$cc" -target "$arch-apple-macos11" -ffreestanding -D__BEGIN_DECLS= -D__END_DECLS= -I"$out/probe" -I"$out/stub" -I"$xnu/osfmk" \
		-DGUEST="$upper" -S -emit-llvm -o "$out/$arch.ll" "$root/tests/mldr/commpage_layout_probe.c"
	sed -nE 's/^@(G_[A-Z0-9_]+) = .*constant i64 (-?[0-9]+).*/#define \1 ((uint64_t) \2LL)/p' "$out/$arch.ll" \
		>> "$out/guest_layout.h"
done

{
	cat <<'END'
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/sysinfo.h>
#include <unistd.h>
#define PRIVATE
#include <arm/cpu_capabilities.h>
#include "commpage.h"
static void emu_arm64_register_memory(uintptr_t address, size_t size, int protection)
{
	(void) address, (void) size, (void) protection;
}
END
	sed -n '/^uintptr_t emu_arm64_setup_commpage(void)$/,/^}/p' "$root/src/startup/mldr/emu/arm64/emu_arm64.c"
} > "$out/emu_commpage.c"
# with mldr's headers only: xnu's arm header must not replace mldr's copy
"$cc" -std=gnu11 -g -O2 -Wall -D_GNU_SOURCE -I"$root/src/startup/mldr" -I"$root/src/startup/mldr/include" -c -o "$out/emu_commpage.o" \
	"$out/emu_commpage.c"
sources="$root/tests/mldr/commpage_layout.c $root/src/startup/mldr/commpage.c $out/emu_commpage.o"
case $(uname -m) in
x86_64)
	sources="$sources $root/src/startup/mldr/cpu_caps_x86.c"
	includes="-I$out/stub -I$xnu/osfmk -I$xnu/darling/include"
	defines=
	;;
aarch64 | arm64)
	includes=
	defines="-DDARLING_EMU=1 -DDARLING_EMU_GUEST_X86_64=1 -DDARLING_EMU_GUEST_I386=1"
	;;
*)
	echo "run-commpage-layout-test.sh: no commpage writer for $(uname -m)" >&2
	exit 2
	;;
esac
# shellcheck disable=SC2086 # word splitting intended
"$cc" -std=gnu11 -g -O2 -Wall -D_GNU_SOURCE $defines -I"$out" $includes -I"$root/src/startup/mldr" \
	-I"$root/src/startup/mldr/include" -o "$out/commpage_layout" $sources
"$out/commpage_layout"

#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# build_libc.sh MUSL OUT [arm64|x86_64|i386|ppc]: compiles the musl files in musl-files.txt plus our glue into OUT/libc/*.o (arm64, x86_64, i386 or ppc Darwin, freestanding).
# Env: ARCH (arm64|x86_64|i386|ppc, default arm64; the third argument wins over it), PPC_PREFIX (required for ARCH=ppc), JOBS (4). arm64 and ppc also compile the time zone file of Darling's Libc from DARLING_LIBC (default: see darling_dir.sh). The trees come from fetch.sh and fetch_darling.sh; nothing in them is modified (the generated bits/alltypes.h goes to OUT/libc/gen).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
M="$(cd "${1:?usage: build_libc.sh MUSL OUT}" && pwd)"; OUT="${2:?usage: build_libc.sh MUSL OUT}"
ARCH="${3:-${ARCH:-arm64}}"
G="$OUT/libc/gen"; O="$OUT/libc/obj"
mkdir -p "$G/bits" "$O"
case "$ARCH" in
arm64)
	CC=clang
	M_ARCH=aarch64
	# -funwind-tables: a C++ exception thrown by a qsort or bsearch comparator unwinds through these objects
	CF=(-target arm64-apple-macos11 -O2 -funwind-tables -ffreestanding -fno-builtin -fno-stack-protector -fno-common -std=c99 -nostdinc
		-D_XOPEN_SOURCE=700 -D__environ=environ -Wno-everything
		-I"$HERE/shim" -I"$G" -I"$M/src/include" -I"$M/src/internal" -I"$M/arch/aarch64" -I"$M/arch/generic" -I"$M/include")
	;;
x86_64)
	CC=clang
	M_ARCH=x86_64
	CF=(-target x86_64-apple-macos10.12 -O2 -ffreestanding -fno-builtin -fno-stack-protector -fno-common -std=c99 -nostdinc
		-D_XOPEN_SOURCE=700 -D__environ=environ -Wno-everything
		-I"$HERE/shim" -I"$G" -I"$M/src/include" -I"$M/src/internal" -I"$M/arch/x86_64" -I"$M/arch/generic" -I"$M/include")
	;;
i386)
	CC=clang
	M_ARCH=i386
	CF=(-target i386-apple-macos10.6 -O2 -ffreestanding -fno-builtin -fno-stack-protector -fno-common -std=c99 -nostdinc
		-D_XOPEN_SOURCE=700 -D__environ=environ -Wno-everything
		-I"$HERE/shim" -I"$G" -I"$M/src/include" -I"$M/src/internal" -I"$M/arch/i386" -I"$M/arch/generic" -I"$M/include")
	;;
ppc)
	: "${PPC_PREFIX:?PPC_PREFIX must be set for ARCH=ppc}"
	CC="$PPC_PREFIX/bin/powerpc-apple-darwin8-gcc"
	M_ARCH=powerpc
	# -fno-toplevel-reorder keeps weak_alias .set directives after their definitions for cctools as
	CF=(-O2 -mlong-double-64 -fPIC -fno-common -fno-stack-protector -fno-toplevel-reorder
		-ffreestanding -fno-builtin -std=c99 -nostdinc
		-D_XOPEN_SOURCE=700 -D__environ=environ -w
		-I"$HERE/shim" -I"$G" -I"$M/src/include" -I"$M/src/internal" -I"$M/arch/powerpc" -I"$M/arch/generic" -I"$M/include")
	;;
*) echo "FAIL: unsupported ARCH=$ARCH" >&2; exit 2 ;;
esac
sed -f "$M/tools/mkalltypes.sed" "$M/arch/$M_ARCH/bits/alltypes.h.in" "$M/include/alltypes.h.in" > "$G/bits/alltypes.h"
# patches/*.patch change copies of single musl files (the fetched tree stays pristine); those copies are compiled in place of the originals
P="$G/patched"; mkdir -p "$P"
for pf in "$HERE"/patches/*.patch; do
	[ -e "$pf" ] || continue
	grep '^+++ b/' "$pf" | sed 's#^+++ b/##' | while read -r rel; do mkdir -p "$P/$(dirname "$rel")"; cp "$M/$rel" "$P/$rel"; done
	patch -s -p1 -d "$P" < "$pf"
done
{
	lists=("$HERE/musl-files.txt")
	if [ "$ARCH" = arm64 ]; then lists+=("$HERE/musl-files-arm64.txt"); fi
	if [ "$ARCH" = ppc ]; then lists+=("$HERE/musl-files-ppc.txt"); fi
	cat "${lists[@]}" | grep -v '^#' | while read -r rel; do if [ -e "$P/$rel" ]; then echo "$P/$rel"; else echo "$M/$rel"; fi; done
	if [ "$ARCH" = i386 ] || [ "$ARCH" = x86_64 ]; then
		echo "$M/src/math/__fpclassifyl.c"
		echo "$M/src/math/__signbitl.c"
	fi
	ls "$HERE"/glue/*.c
} > "$G/files.txt"
while read -r f; do [ -f "$f" ] || { echo "FAIL: missing source $f"; exit 1; }; done < "$G/files.txt"
# object names are unique by directory plus file name, so two sources named alike never overwrite each other
objname() { local n="${1#$M/}"; n="${n#$P/}"; n="${n#$HERE/}"; echo "$O/$(echo "${n%.c}" | tr '/' '_').o"; }
compile() { case "$1" in "$P"/*) "$CC" @"$G/cflags.rsp" -I"$M/$(dirname "${1#$P/}")" -c "$1" -o "$(objname "$1")" ;; *) "$CC" @"$G/cflags.rsp" -c "$1" -o "$(objname "$1")" ;; esac; }
printf '%s\n' "${CF[@]}" > "$G/cflags.rsp"
export -f compile objname; export CC M HERE G O P
while read -r f; do objname "$f"; done < "$G/files.txt" > "$G/objs.txt" # the link takes exactly these, never leftovers of an older list
xargs -P "${JOBS:-4}" -I{} bash -c 'compile {}' < "$G/files.txt"
# arm64 and ppc only: the x86 libSystems export no time zone function
if [ "$ARCH" = arm64 ] || [ "$ARCH" = ppc ]; then
# Time zones are Darling's stdtime/FreeBSD/localtime.c (public domain tzcode), against our own headers (no SDK header is read);
# tzshim/ stands in for Libc's private headers and declares what ours lack. darling-patches/ applies to a copy.
T="$G/darling"; mkdir -p "$T/stdtime/FreeBSD"
. "$HERE/darling_dir.sh"
DL="$(darling_dir "$M" "$HERE/../../../../../..")"
cp "$DL/stdtime/FreeBSD/localtime.c" "$T/stdtime/FreeBSD/localtime.c"
for pf in "$HERE"/darling-patches/*.patch; do patch -s -p1 -d "$T" < "$pf"; done
# what the file defines besides localtime_r, tzset and tzname is renamed: musl has its own gmtime_r and timegm
RN=(); for s in localtime gmtime gmtime_r offtime ctime ctime_r mktime timelocal timegm timeoff time2posix posix2time tzsetwall daylight; do RN+=("-D$s=__ls_tz_$s"); done
if [ "$ARCH" = arm64 ]; then
	TZCC=(clang -target arm64-apple-macos11 -Wno-everything -Werror=implicit-function-declaration); TZINC="$(clang -print-resource-dir)/include"
else
	TZCC=("$CC" -mlong-double-64 -fPIC -fwrapv -Werror-implicit-function-declaration); TZINC="$("$CC" -print-file-name=include)" # -fwrapv: the search in mktime starts by overflowing a 32-bit time_t
fi
"${TZCC[@]}" -O2 -ffreestanding -fno-builtin -fno-stack-protector -fno-common -std=gnu99 -D_FORTIFY_SOURCE=0 \
	-nostdinc -include stdbool.h -I"$HERE/tzshim" -I"$DL/stdtime/FreeBSD" -isystem "$HERE/include" -isystem "$TZINC" -DTZDIR='"/usr/share/zoneinfo"' "${RN[@]}" \
	-c "$T/stdtime/FreeBSD/localtime.c" -o "$O/darling_localtime.o"
echo "$O/darling_localtime.o" >> "$G/objs.txt"
fi
# Nothing sets a thread pointer for musl, so an object that reads it (arm64 TPIDR_EL0, x86 %fs or %gs) crashes the guest. ppc is not
# checked. The mutation probes (MUSL_UNPINNED=1) build such a copy on purpose.
if [ "$ARCH" != ppc ] && [ "${MUSL_UNPINNED:-0}" != 1 ]; then
	case "$ARCH" in arm64) tls='tpidr_el0' ;; *) tls='%[fg]s:' ;; esac
	otool -tv $(cat "$G/objs.txt") > "$G/disasm.txt"
	[ "$(grep -c '\.o:$' "$G/disasm.txt")" -eq "$(wc -l < "$G/objs.txt")" ] || { echo "FAIL: otool did not list every libc object" >&2; exit 1; }
	bad="$(awk -v re="$tls" '/\.o:$/ { o = $0; sub(/.*\//, "", o); next } tolower($0) ~ re { print o }' "$G/disasm.txt" | sort -u | tr '\n' ' ')"
	[ -z "$bad" ] || { echo "FAIL: libc objects read the thread pointer: $bad" >&2; exit 1; }
fi
echo "libc ($ARCH): $(wc -l < "$G/files.txt") sources compiled"

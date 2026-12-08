#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds the M1 fixture, a classic Mac OS application written in 68k assembly (our own source), and checks its
# structure on the host. Running it needs Launch68kApp (plan row L5) and is not part of this script yet.
#
#   build.sh [OUTDIR]
#
# OUTDIR (default $M68K_BUILD_DIR/m1, then $HOME/.cache/m68k-build/m1) receives codeN.bin (the raw segments), m1.rsrc
# (the resource fork as a plain file, which Darling's Resource Manager opens) and m1 (the empty data fork).
# Environment:
#   M68K_TC_PREFIX   m68k-elf binutils (tools/m68k-toolchain/build.sh), default $HOME/opt/m68k-toolchain
#   REZ              an existing Rez; else Rez is built from src/buildtools/Rez into OUTDIR/rez-build
#   BOOST_PREFIX     CMAKE_PREFIX_PATH for that build when Boost (wave, filesystem, thread, regex, program_options)
#                    is not installed system-wide
# Run it under the build lock with a memory cap, e.g.
#   flock -w 900 /tmp/agent-locks/darling-build.lock bash -c 'ulimit -v 4000000; tests/m68k-classic/m1/build.sh'
set -euo pipefail

HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
TOP=$(cd "$HERE/../../.." && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/m1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
MIN_DISK_MB=2048 MIN_MEM_MB=2048

die() { echo "m1/build.sh: $*" >&2; exit 1; }
free_mb() { df -Pm "$1" | awk 'NR==2 {print $4}'; }

for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || die "$TC/m68k-elf-$t not found (run tools/m68k-toolchain/build.sh or set M68K_TC_PREFIX)"; done
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)

# Segments: one object per CODE resource, linked at address 0 so the 4-byte header is the first thing in the file.
# The segments are position independent (PC-relative inside, A5-relative outside): a relocation, a section other than
# .text (an empty .data or .bss is allowed) or any content outside .text is a bug.
for n in 0 1 2 3; do
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	command -v readelf > /dev/null || die "readelf (host binutils) not found"
	[[ $(readelf -r "$OUT/code$n.o") != *"Relocation section"* ]] || die "code$n.o has relocations"
	readelf -SW "$OUT/code$n.o" | sed -nE 's/^ *\[ *[0-9]+\] +//p' | while read -r name type addr off size rest; do
		case $name in
		NULL | .text | .symtab | .strtab | .shstrtab) ;;
		.data | .bss) [[ $((16#$size)) -eq 0 ]] || die "code$n.o has a non-empty $name" ;;
		*) die "code$n.o has an unexpected section $name" ;;
		esac
	done
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
	"$TC/m68k-elf-objcopy" -O binary "$OUT/code$n.elf" "$OUT/code$n.all"
	cmp -s "$OUT/code$n.bin" "$OUT/code$n.all" || die "code$n has content outside .text"
	rm -f "$OUT/code$n.all"
done

# Rez: the in-tree one.
if [[ -n ${REZ:-} ]]; then
	REZ=$(realpath -- "$REZ")
else
	REZ=$OUT/rez-build/rez/Rez
	# Always let the build system decide whether Rez is up to date (any Rez source newer than the binary rebuilds it).
	(( $(free_mb "$OUT") >= MIN_DISK_MB )) || die "less than $MIN_DISK_MB MB free for $OUT: not building Rez"
	mem_mb=$(awk '/^MemAvailable:/ {print int($2 / 1024)}' /proc/meminfo)
	(( mem_mb >= MIN_MEM_MB )) || die "MemAvailable $mem_mb MB < $MIN_MEM_MB MB: not building Rez"
	mkdir -p "$OUT/rez-wrap"
	cat > "$OUT/rez-wrap/CMakeLists.txt" <<CMAKE
cmake_minimum_required(VERSION 3.16)
project(m1-rez CXX)
add_subdirectory("$TOP/src/buildtools/Rez" rez)
CMAKE
	[[ -f $OUT/rez-build/build.ninja ]] || cmake -G Ninja -S "$OUT/rez-wrap" -B "$OUT/rez-build" -DCMAKE_BUILD_TYPE=Release \
		${BOOST_PREFIX:+-DCMAKE_PREFIX_PATH="$BOOST_PREFIX"} > "$OUT/rez-configure.log" 2>&1 \
		|| { tail -20 "$OUT/rez-configure.log" >&2; die "configuring Rez failed"; }
	cmake --build "$OUT/rez-build" -j1 > "$OUT/rez-build.log" 2>&1 || { tail -20 "$OUT/rez-build.log" >&2; die "building Rez failed"; }
fi
[[ -x $REZ ]] || die "Rez not found at $REZ"

# Rez writes a Basilisk II style pair: an empty data fork rez-out/m1 and the resource fork rez-out/.rsrc/m1.
rm -rf "$OUT/rez-out"
mkdir "$OUT/rez-out"
(cd "$OUT" && "$REZ" -o rez-out/m1 "$HERE/m1.r")
cp "$OUT/rez-out/.rsrc/m1" "$OUT/m1.rsrc"
cp "$OUT/rez-out/m1" "$OUT/m1"
[[ ! -s $OUT/m1 ]] || die "the data fork is not empty"

python3 -B -I "$HERE/check_structure.py" "$OUT/m1.rsrc"
python3 -B -I "$HERE/test_check_structure.py" "$OUT/m1.rsrc"
echo "expected M1.result (32 bytes): $(python3 -B -I "$HERE/check_structure.py" --expected-result "$OUT/m1.rsrc")"
echo "fixture: $OUT/m1 (data fork), $OUT/m1.rsrc (resource fork)"

#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds the CFM-68K application fixture (plan rows C3 and C5, section 11.1): a byte-built resource fork with a cfrg 0, an
# rseg 0 descriptor, a PEF container in rseg 1 and three CODE segments, from our own 68k source and "Mac OS Runtime
# Architectures" only, then checks it on the host and prints PASS. Running the application needs C2, C3 and L5 and is not
# part of this script yet.
#
#   build.sh [OUTDIR]
#   build.sh --update-prebuilt     assemble the 68k sources and write prebuilt/ (the .bin files, SOURCES.sha256, TOOLCHAIN)
#   build.sh --check-prebuilt      assemble them and cmp the results with prebuilt/ (needs only the binutils, not Rez)
#
# prebuilt/ is committed because CI has no m68k-elf binutils or Rez; ctest classic_cfm68k_prebuilt (check_prebuilt.py)
# fails when a source or a .bin no longer matches prebuilt/SOURCES.sha256. Run --update-prebuilt after changing
# segloader.s, code0.s, seg1.s, seg2.s or cfm68k.inc.
#
# OUTDIR (default $M68K_BUILD_DIR/cfm68k, then $HOME/.cache/m68k-build/cfm68k) receives the raw resources
# (segloader.bin, code0.bin, seg1.bin, seg2.bin, cfrg.bin, rseg0.bin, rseg1.bin), cfm68k.rsrc (the resource fork as a plain
# file, which Darling's Resource Manager opens), cfm68k (the empty data fork) and the checks' own files.
# Environment:
#   M68K_TC_PREFIX   m68k-elf binutils (tools/m68k-toolchain/build.sh), default $HOME/opt/m68k-toolchain
#   REZ, BOOST_PREFIX   see common/rez.sh
#   CC               host C compiler for the libpef round trip (default cc)
# Run it under the build lock with a memory cap, e.g.
#   flock -w 900 /tmp/agent-locks/darling-build.lock bash -c 'ulimit -v 4000000; tests/m68k-classic/cfm68k/build.sh'
set -euo pipefail

MODE=build
case ${1:-} in
	--check-prebuilt) MODE=check; shift ;;
	--update-prebuilt) MODE=update; shift ;;
esac

HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
TOP=$(cd "$HERE/../../.." && pwd)
COMMON=$HERE/../common
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/cfm68k}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
MIN_DISK_MB=2048 MIN_MEM_MB=2048

die() { echo "cfm68k/build.sh: $*" >&2; exit 1; }
free_mb() { df -Pm "$1" | awk 'NR==2 {print $4}'; }

for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || die "$TC/m68k-elf-$t not found (run tools/m68k-toolchain/build.sh or set M68K_TC_PREFIX)"; done
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
(( $(free_mb "$OUT") >= MIN_DISK_MB )) || die "less than $MIN_DISK_MB MB free for $OUT"
mem_mb=$(awk '/^MemAvailable:/ {print int($2 / 1024)}' /proc/meminfo)
(( mem_mb >= MIN_MEM_MB )) || die "MemAvailable $mem_mb MB < $MIN_MEM_MB MB"

# 68k sources: one object per resource, linked at address 0. Everything is position independent (PC-relative inside, A5
# relative outside), so the image must equal the .text bytes; any other section or a leftover relocation is a bug.
for n in segloader code0 seg1 seg2; do
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional -I "$HERE" -o "$OUT/$n.o" "$HERE/$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/$n.elf" "$OUT/$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/$n.elf" "$OUT/$n.bin"
	"$TC/m68k-elf-objcopy" -O binary "$OUT/$n.elf" "$OUT/$n.all"
	cmp -s "$OUT/$n.bin" "$OUT/$n.all" || die "$n has content outside .text"
	rm -f "$OUT/$n.all"
done

if [[ $MODE != build ]]; then
	PRE=$HERE/prebuilt
	if [[ $MODE == update ]]; then
		mkdir -p "$PRE"
		for n in segloader code0 seg1 seg2; do cp "$OUT/$n.bin" "$PRE/$n.bin"; done
		"$TC/m68k-elf-as" --version | head -1 > "$PRE/TOOLCHAIN"
		(cd "$HERE" && sha256sum segloader.s code0.s seg1.s seg2.s cfm68k.inc prebuilt/{segloader,code0,seg1,seg2}.bin) > "$PRE/SOURCES.sha256"
		echo "updated $PRE"
	else
		for n in segloader code0 seg1 seg2; do
			cmp "$OUT/$n.bin" "$PRE/$n.bin" || die "prebuilt/$n.bin differs from what the assembler makes of $n.s (run --update-prebuilt)"
		done
		python3 -B -I "$HERE/check_prebuilt.py"
	fi
	echo PASS
	exit 0
fi

python3 -B -I "$HERE/gen_container.py" "$OUT"

source "$COMMON/rez.sh"
ensure_rez "$TOP" "$OUT" || { rc=$?; [[ $rc != 77 ]] || { echo "SKIP: cfm68k: no Rez" >&2; exit 77; }; die "no Rez"; }

# Rez writes a Basilisk II style pair: an empty data fork rez-out/cfm68k and the resource fork rez-out/.rsrc/cfm68k.
rm -rf "$OUT/rez-out"
mkdir "$OUT/rez-out"
(cd "$OUT" && "$REZ" -o rez-out/cfm68k "$HERE/cfm68k.r")
cp "$OUT/rez-out/.rsrc/cfm68k" "$OUT/cfm68k.rsrc"
cp "$OUT/rez-out/cfm68k" "$OUT/cfm68k"
[[ ! -s $OUT/cfm68k ]] || die "the data fork is not empty"

# The host checks: the structure from RT alone, then libpef over the container, then the mutations of both.
python3 -B -I "$HERE/check_structure.py" "$OUT/cfm68k.rsrc" --extract "$OUT"
python3 -B -I "$COMMON/incparse.py" --header "$HERE/cfm68k.inc" > "$OUT/layout.h"
P=$TOP/src/libpef
${CC:-cc} -std=c99 -Wall -Wextra -Wpedantic -Wconversion -Wno-sign-conversion -I"$P/include" -I"$OUT" -o "$OUT/roundtrip" \
	"$HERE/roundtrip.c" "$P/pef.c" "$P/pef_pidata.c" "$P/pef_loader.c" "$P/pef_reloc.c" "$P/pef_prepare.c" "$P/pef_exports.c"
"$OUT/roundtrip" "$OUT/container.bin" "$OUT/rseg0.bin"
python3 -B -I "$HERE/test_mutations.py" "$OUT"
echo "fixture: $OUT/cfm68k (data fork), $OUT/cfm68k.rsrc (resource fork)"
echo PASS

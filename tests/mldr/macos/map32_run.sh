#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# tests for the guest rows of the mapper (i386, x86_64-fex); probes in map32_probes.py.
# Sourced by run.sh (sets HERE, OUT, MLDR) or run alone; MACHO_MAP_DIR points MLDR at a scratch copy.
run_map32() {
	[ -n "${HOST_ARCH:-}" ] || . "$HERE/../../../src/startup/mldr/macos/host/host_arch.sh"
	local d="$OUT/map32"; mkdir -p "$d"
	echo "===== guest rows (i386, x86_64-fex)"
	local mk="$HERE/../../../src/startup/mldr/emu/fex/macos/mkguest.py" cf=(-arch "$HOST_ARCH" -O1 -Wall -Wextra -Werror -fno-builtin -fno-stack-protector -ffreestanding -I"$MLDR" -I"$HERE/../../../src/startup/mldr")
	python3 -I "$mk" "$d/i386" --format i386
	python3 -I "$mk" "$d/x64" --format x86_64
	python3 -I "$mk" "$d/fat" --format fat
	for f in macho_map gmem; do clang "${cf[@]}" -c "$MLDR/$f.c" -o "$d/$f.o"; done
	clang -arch "$HOST_ARCH" -O1 -Wall -Wextra -I"$MLDR" "$HERE/driver_gm.c" "$d/macho_map.o" "$d/gmem.o" -o "$d/driver_gm"
	if [ -n "$(nm -u "$d/macho_map.o" | grep -v '_gmem_')" ] || [ -n "$(nm -u "$d/gmem.o")" ]; then echo "FAIL: guest-row objects need libc"; exit 5; fi
	local g="$d/driver_gm"

	want() { # name, expected line (exact), output file
		grep -qxF -- "$2" "$3" || { echo "FAIL: $1: missing '$2' in:"; cat "$3"; exit 4; }
		echo "  ok: $1"
	}
	expect_reject() { # name, expected stderr substring, driver args...
		local name="$1" w="$2" rc=0; shift 2
		"$g" "$@" > /dev/null 2> "$d/neg.err" || rc=$?
		if [ "$rc" -ne 1 ] || ! grep -q "$w" "$d/neg.err"; then echo "FAIL: $name rc=$rc stderr=$(cat "$d/neg.err")"; exit 4; fi
		echo "  ok: $name"
	}
	mut() { python3 -I "$HERE/mutate32.py" "$1" "$d/i386" "$d/mut_$1"; }

	echo "== i386: layout, 4K pages, X kept off the host"
	"$g" i386 "$d/i386" peek 0x1200 5 peek 0x2000 4 hole 0x3000 hole 0x1000 > "$d/i386.out"
	want "entry is eip of LC_UNIXTHREAD (word 10)" "entry 0x1200" "$d/i386.out"
	want "__PAGEZERO is not mapped" "seg __PAGEZERO unmapped" "$d/i386.out"
	want "file offsets resolve to host addresses of the window" "fileptr 0x200: 68 0b 00 00 00" "$d/i386.out"
	want "__TEXT is r-x in the file, read-only in gmem" "seg __TEXT guest 0x1000 size 0x1000 prot 5 gmem 1" "$d/i386.out"
	want "__DATA is rw-" "seg __DATA guest 0x2000 size 0x1000 prot 3 gmem 3" "$d/i386.out"
	want "code bytes arrive at the 4K offset" "peek 0x1200: 68 0b 00 00 00" "$d/i386.out"
	want "data file bytes" "peek 0x2000: 00 00 00 00" "$d/i386.out"
	want "4K hole inside a populated 16K host page is unmapped" "hole 0x3000 gmem -12" "$d/i386.out"
	want "a text and a data page share one 16K host page with different prot" "hole 0x1000 gmem 1" "$d/i386.out"

	echo "== i386: bss tail"
	mut tail
	"$g" i386 "$d/mut_tail" peek 0x20f8 16 > "$d/tail.out"
	want "bytes after filesize in the last file page read as zero" "peek 0x20f8: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00" "$d/tail.out"

	mut tail_eq
	"$g" i386 "$d/mut_tail_eq" peek 0x2100 16 > "$d/tail_eq.out"
	want "no bss: bytes after filesize still read as zero" "peek 0x2100: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00" "$d/tail_eq.out"
	mut top
	"$g" i386 "$d/mut_top" > "$d/top.out"
	want "a segment ending exactly at the window top is accepted" "seg __DATA guest 0xfffff000 size 0x1000 prot 3 gmem 3" "$d/top.out"
	mut xonly
	"$g" i386 "$d/mut_xonly" > "$d/xonly.out"
	want "an execute-only segment is readable for the JIT" "seg __TEXT guest 0x1000 size 0x1000 prot 4 gmem 1" "$d/xonly.out"
	mut tail_ro
	"$g" i386 "$d/mut_tail_ro" peek 0x20f8 16 > "$d/tail_ro.out"
	want "the zero tail of a read-only data segment too" "peek 0x20f8: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00" "$d/tail_ro.out"
	want "and the segment ends read-only in gmem" "seg __DATA guest 0x2000 size 0x1000 prot 1 gmem 1" "$d/tail_ro.out"
	mut bss
	"$g" i386 "$d/mut_bss" peek 0x4000 4 hole 0x4000 hole 0x5000 > "$d/bss.out"
	want "bss pages past the file bytes are zero" "peek 0x4000: 00 00 00 00" "$d/bss.out"
	want "and mapped rw" "hole 0x4000 gmem 3" "$d/bss.out"
	want "the bss ends at vmsize" "hole 0x5000 gmem -12" "$d/bss.out"
	mut pie
	"$g" i386 "$d/mut_pie" peek 0x80000200 5 > "$d/pie.out"
	want "a PIE image slides to the 2 GiB mark" "entry 0x80000200" "$d/pie.out"
	want "text is slid too" "seg __TEXT guest 0x80000000 size 0x1000 prot 5 gmem 1" "$d/pie.out"
	want "and its bytes are there" "peek 0x80000200: 68 0b 00 00 00" "$d/pie.out"

	echo "== x86_64-fex row"
	"$g" x86_64fex "$d/x64" peek 0x100000200 5 > "$d/x64.out"
	want "entry is rip of the 64-bit thread state (word 16)" "entry 0x100000200" "$d/x64.out"
	want "x86_64 4 GiB __PAGEZERO is not mapped" "seg __PAGEZERO unmapped" "$d/x64.out"
	want "x86_64 text at 4 GiB" "seg __TEXT guest 0x100000000 size 0x1000 prot 5 gmem 1" "$d/x64.out"

	echo "== fat selection by row"
	"$g" i386 "$d/fat" peek 0x1200 5 > "$d/fat32.out"
	want "i386 row takes the i386 slice" "entry 0x1200" "$d/fat32.out"
	want "and maps its bytes, not the other slice's" "peek 0x1200: 68 0b 00 00 00" "$d/fat32.out"
	"$g" x86_64fex "$d/fat" peek 0x100000200 5 > "$d/fat64.out"
	want "x86_64-fex row takes the x86_64 slice" "entry 0x100000200" "$d/fat64.out"
	want "and maps its bytes" "peek 0x100000200: b8 04 00 00 02" "$d/fat64.out"
	mut fat4k
	"$g" i386 "$d/mut_fat4k" peek 0x1200 5 > "$d/fat4k.out"
	want "a slice on a 4K boundary maps (the 4K row alignment)" "peek 0x1200: 68 0b 00 00 00" "$d/fat4k.out"

	echo "== negative inputs must exit 1 with a message"
	for spec in "wx:writable+executable" "unaligned:unaligned segment" "beyond_eof:beyond end of image" "bad_thread:bad LC_UNIXTHREAD" \
		"bad_count:bad LC_UNIXTHREAD" "entry_nonexec:entry not inside" "outside_hi:outside guest window" "outside_lo:outside guest window" \
		"wide_magic:not a Mach-O for this" "short_seg:short segment command" "overlap_seg:overlaps another" \
		"short_thread:bad LC_UNIXTHREAD" "fat_unaligned:unaligned fat slice" "fat_x64_only:no matching fat slice"; do
		kind="${spec%%:*}"; mut "$kind"
		expect_reject "crafted $kind" "${spec#*:}" i386 "$d/mut_$kind"
	done
	expect_reject "64-bit image on the i386 row" "not a Mach-O for this" i386 "$d/x64"
	expect_reject "32-bit image on the x86_64-fex row" "not a Mach-O for this" x86_64fex "$d/i386"
	head -c 100 "$d/i386" > "$d/trunc"
	expect_reject "truncated file" "exceed header" i386 "$d/trunc"
	expect_reject "second image of another row" "one process maps one architecture only" i386 "$d/i386" then x86_64fex "$d/x64"
	expect_reject "host row with a window base" "host rows map at their own addresses" arm64 "$d/i386"
	echo "map32 OK"
}
[ "${BASH_SOURCE[0]}" != "$0" ] || { set -euo pipefail; HERE="$(cd "$(dirname "$0")" && pwd)"; REPO="$(cd "$HERE/../../.." && pwd)"
	OUT="${OUT:-$REPO/build-macos/tests}"; MLDR="${MACHO_MAP_DIR:-$HERE/../../../src/startup/mldr/macos}"; run_map32; }

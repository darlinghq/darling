#!/bin/bash
# Build and test the unified Mach-O mapper (src/startup/mldr/macos/macho_map.c) for arm64 and x86_64,
# then the in-launcher binder (binder_run.sh, mutation probes in binder_probes.py), the private
# libSystem (libsystem_run.sh, probes in libsystem_probes.sh) and the i386 and x86_64-fex guest rows
# (map32_run.sh, mutation probes in map32_probes.py).
# Output goes to $OUT (default build-macos/tests). MACHO_MAP_DIR overrides the mldr source dir
# (used to run mutation probes against a scratch copy). The x86_64 half needs Rosetta and runs only with RUN_X86_ROSETTA=1.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/tests}"
MLDR="${MACHO_MAP_DIR:-$REPO/src/startup/mldr/macos}"
# thr_mach, mach_m4 and mach_m6 below need the guest dyld: say so before the earlier parts have run
. "$HERE/need_dyld.sh"
need_dyld "${PREBUILT_DYLD_DIR:-${DYLD_OUT:-$HERE/../../../build-macos/dyld/out}}"
refuse_shared "$OUT"
mkdir -p "$OUT"
SDK="$(xcrun --show-sdk-path)"
. "$HERE/../../../src/startup/mldr/macos/host/host_arch.sh"
require_host_arch arm64 "the arm64 leg runs natively; the x86_64 leg is a Rosetta harness from an arm64 host"

CHILD=""
trap '[ -n "$CHILD" ] && kill "$CHILD" 2>/dev/null || true' EXIT

cat > "$OUT/ent.plist" <<'EOF'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>com.apple.security.get-task-allow</key><true/></dict></plist>
EOF

run_arch() { # arch: arm64 | x86_64
	local arch="$1" d="$OUT/$1"
	local ibase_a ibase_b ibase_low pz
	local other="x86_64"; [ "$arch" = "x86_64" ] && other="arm64"
	if [ "$arch" = "arm64" ]; then
		ibase_a=0x10000000000; ibase_b=0x10100000000; ibase_low=0x300000000; pz=0x4000
	else
		ibase_a=0x200000000; ibase_b=0x300000000; ibase_low=0x7ff000000000; pz=0x1000 # low = over the launcher
	fi
	mkdir -p "$d"
	echo "===== $arch"

	img() { # name, define, entry, base, arch
		clang -arch "$5" -O1 -fno-stack-protector -ffreestanding -nostdlib -static "-D$2" "-Wl,-e,_$3" \
			"-Wl,-image_base,$4" "-Wl,-pagezero_size,$pz" "$HERE/images.c" -I"$MLDR" -o "$d/$1"
		codesign -s - -f "$d/$1"
	}
	img imga IMG_A a_entry "$ibase_a" "$arch"
	img imgb IMG_B b_entry "$ibase_b" "$arch"
	img imgt IMG_T t_entry "$ibase_a" "$arch"
	img img_low IMG_A a_entry "$ibase_low" "$arch"
	clang -arch "$other" -O1 -ffreestanding -nostdlib -static -DIMG_A -Wl,-e,_a_entry -Wl,-image_base,0x10000000000 \
		-Wl,-pagezero_size,0x4000 "$HERE/images.c" -I"$MLDR" -o "$d/imga_other" # foreign slice, never run

	# launcher: the mapper must have no undefined symbols (no host libc), checked on the object
	local cflags=(-arch "$arch" -O1 -fno-stack-protector -ffreestanding -fno-builtin -I"$MLDR" -I"$REPO/src/startup/mldr")
	clang "${cflags[@]}" -c "$MLDR/macho_map.c" -o "$d/macho_map.o"
	clang "${cflags[@]}" -c "$HERE/driver.c" -o "$d/driver.o"
	clang "${cflags[@]}" -c "$MLDR/gmem.c" -o "$d/gmem.o"
	# macho_map.o may call only gmem (guest rows); gmem.o and the rest must need nothing
	if [ -n "$(nm -u "$d/macho_map.o" | grep -v '_gmem_')" ] || [ -n "$(nm -u "$d/gmem.o")" ]; then echo "FAIL: undefined symbols:"; nm -u "$d/macho_map.o" "$d/gmem.o"; exit 5; fi
	if [ -n "$(nm -u "$d/driver.o" | grep -v '^_macho_')" ]; then echo "FAIL: driver.o has undefined symbols besides macho_*:"; nm -u "$d/driver.o"; exit 5; fi
	echo "  ok: macho_map.o and driver.o have no undefined symbols"
	if [ "$arch" = "arm64" ]; then # dynamic exe (kernel rejects static arm64), own entry; libSystem linked only for dyld
		clang -arch arm64 -nostdlib -Wl,-e,_start -L"$SDK/usr/lib" -lSystem "$d/macho_map.o" "$d/gmem.o" "$d/driver.o" -o "$d/launcher"
	else
		clang -arch x86_64 -nostdlib -static -Wl,-e,_start -Wl,-image_base,0x7ff000000000 "$d/macho_map.o" "$d/gmem.o" "$d/driver.o" -o "$d/launcher"
	fi
	codesign -s - -f --entitlements "$OUT/ent.plist" "$d/launcher"
	local L=(); if [ "$arch" = "x86_64" ]; then L=(arch -x86_64); fi
	launch() { ${L[@]+"${L[@]}"} "$d/launcher" "$@"; }

	echo "== run"
	launch "$d/imga" "$d/imgb" | tee "$d/run.out"
	grep -qx "a data ok" "$d/run.out"
	grep -qx "b data ok" "$d/run.out"

	expect_reject() { # name, expected stderr substring, args...
		local name="$1" want="$2"; shift 2
		local rc=0
		launch "$@" > /dev/null 2> "$d/neg.err" || rc=$?
		if [ "$rc" -ne 1 ] || ! grep -q "$want" "$d/neg.err"; then
			echo "FAIL: $name rc=$rc stderr=$(cat "$d/neg.err")"; exit 4
		fi
		echo "  ok: $name"
	}
	mut() { python3 -I "$HERE/mutate.py" "$1" "$arch" "$d/imga" "$d/mut_$1"; }

	echo "== fat slice selection"
	lipo -create "$d/imga" "$d/imga_other" -output "$d/fat_a"
	lipo -create "$d/imgb" "$d/imga_other" -output "$d/fat_b"
	launch "$d/fat_a" "$d/fat_b" > "$d/fat.out"
	grep -qx "a data ok" "$d/fat.out" && grep -qx "b data ok" "$d/fat.out"
	echo "  ok: lipo fat (both arches) runs the $arch slice"
	for kind in fat_ok64 fat_le32 fat_le64; do
		mut "$kind"; launch "$d/mut_$kind" "$d/imgb" | grep -qx "b data ok" || { echo "FAIL: $kind did not run the slice"; exit 4; }
		echo "  ok: $kind runs the slice"
	done

	echo "== negative inputs must exit 1 with a message, never crash"
	expect_reject "outside guest window / over launcher" "outside guest window" "$d/img_low" "$d/imgb"
	expect_reject "missing file" "open failed" "$d/nonexistent" "$d/imgb"
	head -c 100 "$d/imga" > "$d/trunc"
	expect_reject "truncated file" "exceed header" "$d/trunc" "$d/imgb"
	printf 'not a macho file at all, just text padding to exceed header size....' > "$d/junk"
	expect_reject "bad magic" "not a Mach-O for this" "$d/junk" "$d/imgb"
	cp "$d/imga" "$d/cmdsize0"
	printf '\0\0\0\0' | dd of="$d/cmdsize0" bs=1 seek=36 conv=notrunc 2>/dev/null
	expect_reject "cmdsize 0" "bad cmdsize" "$d/cmdsize0" "$d/imgb"
	expect_reject "same image twice (segment overlap)" "overlaps another" "$d/imgb" "$d/imgb"
	expect_reject "wrong-arch thin image" "not a Mach-O for this" "$d/imga_other" "$d/imgb"
	for spec in "wx:writable+executable" "unaligned:unaligned segment" "beyond_eof:beyond end of image" \
		"bad_thread:bad LC_UNIXTHREAD" "entry_nonexec:entry not inside" "truncated_lc:truncated load command" \
		"overlap_seg:overlaps another" "outside_hi:outside guest window" "outside_lo:outside guest window" \
		"fat_wrong_arch:no matching fat slice" "fat_bad_off:fat slice offset beyond end of file" "fat_off_in_table:fat slice offset inside table" \
		"fat_size_overflow:fat slice size beyond end of file" "fat_empty:fat slice empty" "fat_unaligned:unaligned fat slice" "fat_count_huge:bad fat header" \
		"fat_seg_beyond_slice:beyond end of image"; do
		kind="${spec%%:*}"; want="${spec#*:}"
		mut "$kind"
		expect_reject "crafted $kind" "$want" "$d/mut_$kind" "$d/imgb"
	done

	echo "== bss tail: bytes after filesize in the last file page read as zero"
	for kind in tail tail_ro; do
		read -r taddr tlen < <(python3 -I "$HERE/mutate.py" "$kind" "$arch" "$d/imgt" "$d/mut_$kind")
		launch "$d/mut_$kind" --tail "$taddr" "$tlen" $([ "$kind" = tail_ro ] && echo ro) > "$d/$kind.out"
		grep -qx "tail zero ok" "$d/$kind.out" || { echo "FAIL: $kind: $(cat "$d/$kind.out")"; exit 6; }
		echo "  ok: $kind ($tlen bytes at $taddr)"
	done

	if [ "$arch" = "arm64" ]; then
		echo "== quirk_exec_mmap (pins the QUIRK in macho_map.c)"
		clang -arch arm64 "$HERE/quirk_exec_mmap.c" -o "$d/quirk_exec_mmap"
		"$d/quirk_exec_mmap" "$d/imga"
	fi

	echo "== region check (lldb)"
	${L[@]+"${L[@]}"} "$d/launcher" "$d/imga" "$d/imgb" 8 > "$d/sleeper.out" 2> "$d/sleeper.err" &
	CHILD=$!
	for _ in $(seq 1 50); do grep -q "launcher: done" "$d/sleeper.err" && break; sleep 0.1; done
	lldb --batch -p "$CHILD" -o "memory region --all" -o "detach" 2> "$d/lldb.err" | grep -E '^\[0x' > "$d/regions.txt" || true
	wait "$CHILD" || true; CHILD=""
	test -s "$d/regions.txt" || { echo "FAIL: no region listing (lldb attach failed?)"; cat "$d/lldb.err"; exit 2; }
	local ra rb; ra=$(printf '%016x' "$ibase_a"); rb=$(printf '%016x' "$ibase_b")
	grep -q "^\[0x$ra-0x[0-9a-f]*) r-x" "$d/regions.txt"
	grep -q "^\[0x$rb-0x[0-9a-f]*) r-x" "$d/regions.txt"
	if [ "$arch" = "x86_64" ]; then grep -q '^\[0x00007ff000000000-0x[0-9a-f]*) r-x' "$d/regions.txt"; fi
	echo "  ok: guest text regions present ($(wc -l < "$d/regions.txt") regions)"
	echo "$arch OK"
}

# Rosetta is not part of the product: x86 guests run under FEX. The x86_64 host-mapper tests need
# Rosetta, so they only run on request (RUN_X86_ROSETTA=1) as a dev cross-check of the mapper.
[ "$(sysctl -n sysctl.proc_translated)" = "0" ] || { echo "FAIL: test shell runs under Rosetta"; exit 8; }
run_arch arm64
. "$HERE/binder_run.sh"
run_binder
. "$HERE/libsystem_run.sh"
run_libsystem
. "$HERE/map32_run.sh"
run_map32
# Mach layer M0: each script is standalone (MACH_KILLS=1 adds the probes that end in SIGKILL and leave crash reports)
for t in machsrv_unit machsrv_dict_unit machsrv_table_unit libsystem_mach libsystem_machmsg libsystem_machbs libsystem_bootstrap machsrv_symgate machsrv_run machlaunch_run machsrv_m1_run libsystem_thr_mach mach_m4 mach_m6; do "$HERE/$t.sh"; done
if [ "${RUN_X86_ROSETTA:-0}" = "1" ]; then
	arch -x86_64 /usr/bin/true 2> /dev/null || { echo "FAIL: RUN_X86_ROSETTA=1 but Rosetta is not installed"; exit 7; }
	run_arch x86_64
	echo "mapper OK (arm64, x86_64 via Rosetta)"
else
	echo "mapper OK (arm64 only; x86_64 mapper tests skipped, set RUN_X86_ROSETTA=1)"
fi
echo "mutation probes (slow, run separately): python3 -I tests/mldr/macos/binder_probes.py; python3 -I tests/mldr/macos/gmem_probes.py; python3 -I tests/mldr/macos/map32_probes.py"

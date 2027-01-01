#!/bin/bash
# Build and test the in-launcher binder. Sourced by run.sh (which sets HERE, OUT, MLDR, SDK) or
# run alone; MACHO_MAP_DIR points MLDR at a scratch copy (mutation probes in binder_probes.py).
set -euo pipefail
if [ -z "${HERE:-}" ]; then
	HERE="$(cd "$(dirname "$0")" && pwd)"
	REPO="$(cd "$HERE/../../.." && pwd)"
	OUT="${OUT:-$REPO/build-macos/tests}"
	MLDR="${MACHO_MAP_DIR:-$REPO/src/startup/mldr/macos}"
	mkdir -p "$OUT"
	. "$HERE/../../../src/startup/mldr/macos/host/host_arch.sh"
	require_host_arch arm64 "arm64-native guests run in-process (co-residence path)"
	cat > "$OUT/ent.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>com.apple.security.get-task-allow</key><true/></dict></plist>
PLIST
	STANDALONE=1
fi

run_binder() {
	local d="$OUT/binder" ok=0
	mkdir -p "$d/stub"
	echo "===== binder (arm64)"
	cp "$HERE/binder_libSystem.tbd" "$d/stub/libSystem.tbd"

	# The guest and the dylib link only against the empty libSystem stand-in, never the SDK one.
	clang -arch arm64 -dynamiclib -nostdlib -Wl,-no_fixup_chains -Wl,-headerpad,0x1000 -install_name @rpath/libsys.dylib \
		-L"$d/stub" -lSystem "$HERE/binder_libsys.s" -o "$d/libsys.dylib"
	for g in guest synth; do # headerpad leaves room for the crafted load commands
		clang -arch arm64 -O1 -fno-stack-protector -ffreestanding -nostdlib -Wl,-e,_start -Wl,-headerpad,0x1000 \
			-Wl,-no_fixup_chains -Wl,-bind_at_load -L"$d/stub" -lSystem -L"$d" -lsys "$HERE/binder_$g.c" -o "$d/$g"
	done
	# the same guest with room for a full header buffer of load commands
	clang -arch arm64 -O1 -fno-stack-protector -ffreestanding -nostdlib -Wl,-e,_start -Wl,-headerpad,0x11000 -Wl,-no_fixup_chains -Wl,-bind_at_load -L"$d/stub" -lSystem -L"$d" -lsys "$HERE/binder_guest.c" -o "$d/roomy" # arch-lint: guest
	codesign -s - -f "$d/libsys.dylib" "$d/guest" "$d/synth" "$d/roomy" 2> /dev/null
	if otool -L "$d/guest" "$d/libsys.dylib" | grep -q '/usr/lib'; then echo "FAIL: test images link a system dylib"; exit 5; fi
	otool -l "$d/libsys.dylib" | grep -q 'vmaddr 0x0000000000000000' || { echo "FAIL: dylib is not linked at 0, slide untested"; exit 5; }
	echo "  ok: test images built, no system dylib dependency, dylib linked at 0 (slid by the mapper)"

	local cflags=(-arch "$HOST_ARCH" -O1 -fno-stack-protector -ffreestanding -fno-builtin -I"$MLDR" -I"$REPO/src/startup/mldr")
	for f in "$MLDR/macho_map.c" "$MLDR/gmem.c" "$MLDR/binder.c" "$HERE/binder_driver.c"; do
		clang "${cflags[@]}" -Wall ${BINDER_WERROR--Werror} -c "$f" -o "$d/$(basename "$f" .c).o"
	done
	if [ -n "$(nm -u "$d/macho_map.o" | grep -v '_gmem_')" ] || [ -n "$(nm -u "$d/gmem.o")" ]; then echo "FAIL: macho_map.o or gmem.o has undefined symbols"; exit 5; fi
	for o in binder binder_driver; do # only the mapper's own symbols may be undefined
		if [ -n "$(nm -u "$d/$o.o" | grep -v '^_macho_\|^_binder_\|^_gmem_')" ]; then echo "FAIL: $o.o has undefined symbols"; nm -u "$d/$o.o"; exit 5; fi
	done
	echo "  ok: macho_map.o, binder.o and the driver have no undefined symbols"
	clang -arch "$HOST_ARCH" -nostdlib -Wl,-e,_start -L"$SDK/usr/lib" -lSystem "$d"/macho_map.o "$d"/gmem.o "$d"/binder.o "$d"/binder_driver.o -o "$d/launcher"
	codesign -s - -f --entitlements "$OUT/ent.plist" "$d/launcher"

	echo "== positive: guest calls through bound functions"
	"$d/launcher" "$d/guest" "$d/libsys.dylib" 2>&1 | tee "$d/run.out"
	grep -qx "hello via binder" "$d/run.out"
	grep -qx "via rebased data pointer" "$d/run.out"
	grep -qx "read-only segments ok" "$d/run.out"

	mut() { python3 -I "$HERE/binder_mutate.py" "$1" "$2" "$d/mut_$3"; } # kind, source, output name
	# 10 s watchdog: a hang must fail the test, not stall it
	run_guest() { perl -e 'alarm 10; exec @ARGV' "$d/launcher" "$@"; }
	expect_ok() { # name, want stdout line, exe, dylib
		run_guest "$3" "$4" > "$d/ok.out" 2> "$d/ok.err" || { echo "FAIL: $1 rc=$? $(cat "$d/ok.err")"; exit 4; }
		grep -qx "$2" "$d/ok.out" || { echo "FAIL: $1 printed $(cat "$d/ok.out")"; exit 4; }
		echo "  ok: $1"
	}
	expect_bad() { # name, expected stderr substring, exe, dylib
		local rc=0
		run_guest "$3" "$4" > /dev/null 2> "$d/neg.err" || rc=$?
		if [ "$rc" -ne 1 ] || ! grep -qF "$2" "$d/neg.err"; then
			echo "FAIL: crafted $1 rc=$rc stderr=$(cat "$d/neg.err")"; exit 4
		fi
		echo "  ok: crafted $1"
	}
	echo "== positive: hand-built opcode streams, odd images"
	mut synth_rebase "$d/libsys.dylib" synth_lib; mut synth_bind "$d/synth" synth_exe
	expect_ok "every rebase and bind opcode" "synth ok" "$d/mut_synth_exe" "$d/mut_synth_lib"
	mut zerofill_first "$d/guest" zerofill_first
	expect_ok "LC_MAIN skips a zerofill segment at file offset 0" "hello via binder" "$d/mut_zerofill_first" "$d/libsys.dylib"
	mut sym_exact "$d/libsys.dylib" sym_exact
	expect_ok "external symbols ending exactly at the symbol count" "hello via binder" "$d/guest" "$d/mut_sym_exact"
	mut unixthread "$d/guest" unixthread
	expect_ok "LC_UNIXTHREAD entry is slid" "hello via binder" "$d/mut_unixthread" "$d/libsys.dylib"
	mut deps_edge "$d/roomy" deps_edge; mut cmds_edge "$d/roomy" cmds_edge
	expect_ok "the largest number of dylib dependencies" "hello via binder" "$d/mut_deps_edge" "$d/libsys.dylib"
	expect_ok "load commands that fill the header buffer" "hello via binder" "$d/mut_cmds_edge" "$d/libsys.dylib"
	mut name_edge "$d/guest" name_edge
	expect_ok "a dylib name of 1023 bytes" "hello via binder" "$d/mut_name_edge" "$d/libsys.dylib"
	mut max_deps "$d/roomy" max_deps; mut max_cmds "$d/roomy" max_cmds
	expect_bad "max_deps" "too many dylib dependencies" "$d/mut_max_deps" "$d/libsys.dylib"
	expect_bad "max_cmds" "load commands exceed header buffer" "$d/mut_max_cmds" "$d/libsys.dylib"
	echo "== negative: crafted executables (binds)"
	local spec kind want
	for spec in "bad_opcode:bind bad opcode" "ordinal_range:bind dylib ordinal out of range" \
		"ordinal_unloaded:bind ordinal names a dylib that is not loaded" "special_ordinal:bind special dylib ordinal unsupported" \
		"symbol_missing:bind symbol not found" "seg_index:bind bad segment index" \
		"bind_pagezero:bind target segment is not mapped" "bind_offset:bind target outside segment" \
		"bind_ro:bind target segment not writable" "trunc_symbol:bind opcode stream truncated in symbol name" \
		"no_done:bind opcode stream ends without DONE" "trunc_uleb:bind opcode stream truncated in uleb128" \
		"trunc_sleb:bind opcode stream truncated in sleb128" "uleb_overflow:bind uleb128 overflow" \
		"no_symbol:bind no symbol set" "bad_type:bind type is not pointer" "threaded:bind threaded binds unsupported" \
		"bind_oob:bind info outside the mapped file" "lazy:bind lazy binds unsupported" "weak:bind weak binds unsupported" \
		"chained:fixups chained fixups unsupported" "dylib_nameoff:bad dylib name offset" \
		"dylib_unterminated:unterminated dylib name" "ordinal_edge:bind dylib ordinal out of range" \
		"bind_unaligned:bind target not 8-byte aligned" "bind_end:bind target outside segment" "bind_past:bind target outside segment" \
		"bind_huge_n:bind target outside segment" "bind_run_wrap:bind run overflows" "bind_stride_wrap:bind stride overflows" \
		"bind_post_wrap:bind stride overflows" "uleb_long:bind uleb128 overflow" "uleb_bit1:bind uleb128 overflow" "bind_vmsize4:bind target outside segment" "sleb_overflow:bind sleb128 overflow" \
		"max_segs:too many segments in one image" "dylib_name_long:dylib name too long" \
		"info_short:short LC_DYLD_INFO" "symtab_short:short LC_SYMTAB" "dysymtab_short:short LC_DYSYMTAB" "main_short:short LC_MAIN"; do
		kind="${spec%%:*}"; want="${spec#*:}"
		python3 -I "$HERE/binder_mutate.py" "$kind" "$d/guest" "$d/mut_$kind"
		expect_bad "$kind" "$want" "$d/mut_$kind" "$d/libsys.dylib"
	done
	echo "== negative: crafted dylibs (rebase, symbol table)"
	for spec in "rebase_outside:rebase target outside segment" "rebase_unaligned:rebase target not 8-byte aligned" \
		"rebase_end:rebase target outside segment" "rebase_huge_n:rebase target outside segment" \
		"rebase_run_wrap:rebase run overflows" "rebase_stride_wrap:rebase stride overflows" "rebase_segidx:rebase bad segment index" \
		"rebase_ro:rebase target segment not writable" "rebase_badop:rebase bad opcode" \
		"rebase_trunc:rebase opcode stream truncated in uleb128" "rebase_no_done:rebase opcode stream ends without DONE" \
		"rebase_type:rebase type is not pointer" "sym_extdef:bind dylib symbol table bad extdef range" \
		"sym_stroff:bind dylib symbol table outside the mapped file" "sym_strx:bind dylib symbol name outside string table"; do
		kind="${spec%%:*}"; want="${spec#*:}"
		python3 -I "$HERE/binder_mutate.py" "$kind" "$d/libsys.dylib" "$d/mut_$kind"
		expect_bad "$kind" "$want" "$d/guest" "$d/mut_$kind"
	done
	echo "== negative: symbol lookup and installed names (two crafted inputs each)"
	for kind in sym_t0e sym_t03 sym_t01; do # not an external defined symbol: must not satisfy the bind
		mut $kind "$d/libsys.dylib" $kind
		expect_bad "$kind" "bind symbol not found" "$d/guest" "$d/mut_$kind"
	done
	mut sym_unterminated "$d/libsys.dylib" sym_unterminated; mut symbol_missing "$d/guest" symbol_missing_exe
	expect_bad "sym_unterminated" "bind dylib symbol name unterminated" "$d/mut_symbol_missing_exe" "$d/mut_sym_unterminated"
	mut no_id "$d/libsys.dylib" no_id; mut empty_dep "$d/guest" empty_dep
	expect_bad "no_id with an empty dependency name" "bind ordinal names a dylib that is not loaded" "$d/mut_empty_dep" "$d/mut_no_id"
	echo "binder OK"
}

if [ -n "${STANDALONE:-}" ]; then
	SDK="$(xcrun --show-sdk-path)"
	run_binder
fi

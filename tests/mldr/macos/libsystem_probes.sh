#!/bin/bash
# Mutation probes for libsystem_run.sh: each breaks one thing in a scratch copy and the check must
# fail. Sourced by libsystem_run.sh (needs libsys_build, libsys_check, OUT, HERE, LIBSYS_DIR).
# probe_build VARIANT: build, or exit 6 (a probe error is never a catch)
probe_build() {
	if ! libsys_build "$1" > "$OUT/libsystem/$1.build" 2>&1 || [ ! -s "$OUT/libsystem/$1/libSystem.B.dylib" ] || [ ! -x "$OUT/libsystem/$1/launcher" ]; then
		echo "FAIL: probe $1 did not build (probe error, not a catch): $(tail -2 "$OUT/libsystem/$1.build" | tr '\n' ' ')"; exit 6
	fi
}
probe_check() { # VARIANT LABEL: the check must fail
	if libsys_check "$1" > "$OUT/libsystem/$1.msg" 2>&1; then echo "FAIL: probe $2 was not caught"; exit 6; fi
	echo "  ok: probe '$2' caught ($(head -c 90 "$OUT/libsystem/$1.msg" | head -1))"
}
probe_src() { # NAME FILE SED_EXPR: build a variant with the dylib source mutated; the check must fail
	local name="$1" file="$2" expr="$3" src="$OUT/libsystem/src_$1"
	rm -rf "$src"; cp -R "$LIBSYS_DIR" "$src"
	sed -i '' -e "$expr" "$src/$file"
	if cmp -s "$LIBSYS_DIR/$file" "$src/$file"; then echo "FAIL: probe $name changed nothing"; exit 6; fi
	LIBSYS_DIR="$src" probe_build "p_$name"
	probe_check "p_$name" "$name"
}

run_libsystem_probes() {
	echo "== mutation probes (each must be caught)"
	# install-name mapping in the driver: table entry no longer matches the guest's dependency
	DRIVER_DEFS='-DLIBSYSTEM_INSTALL_NAME="/usr/lib/libSystem.B.dylibX"' probe_build p_map
	probe_check p_map "install-name mapping"
	# self-test: an unassemblable variant must be a probe error (exit 6), never a catch
	local st=0
	( probe_src selftest libsystem.s 's/mov x16, #93/bogus x16, #93/' ) > "$OUT/libsystem/selftest.msg" 2>&1 || st=$?
	if [ "$st" -ne 6 ] || ! grep -q "did not build (probe error" "$OUT/libsystem/selftest.msg"; then echo "FAIL: broken variant not reported as a probe error (rc=$st)"; exit 6; fi
	echo "  ok: self-test: an unassemblable variant is a probe error, not a catch"
	probe_src write_number libsystem.s 's/^STUB write, 4$/STUB write, 20/'
	probe_src getpid_number libsystem.s 's/^STUB getpid, 20$/STUB getpid, 999/'
	probe_src exit_number libsystem_dyld.c 's/_exit(status);/_exit(status + 1);/'
	probe_src _exit_number libsystem.s 's/^STUB _exit, 1$/STUB _exit, 999/'
	probe_src nanosleep_number libsystem.s 's/mov x16, #93/mov x16, #999/'
	probe_src errno_not_stored libsystem_thread.c 's/^\t\*libsystem_errno_ptr() = e;/\t*libsystem_errno_ptr() = 0;/'
	probe_src errno_wrong_slot libsystem.s 's/^\tb _libsystem_errno_ptr/\tb _libsystem_thread_key/'
	probe_src nanosleep_nsec_dropped libsystem.s 's/udiv x3, x3, x4/mov x3, #0/'
	probe_src nanosleep_no_range_check libsystem.s 's/b.hs Lnsec_bad/nop/'
	probe_src carry_ignored libsystem.s 's/b.cs Lseterr/b.cc Lseterr/'
	probe_src error_return_value libsystem_thread.c 's/^\treturn -1;/\treturn 0;/'

	# the strip_dep.py tests must notice a removed check
	local sd="$OUT/libsystem/strip_mut"; rm -rf "$sd"; mkdir -p "$sd"
	sed 's/if cmd != 0xc: die(/if False: die(/' "$LIBSYS_DIR/strip_dep.py" > "$sd/strip_dep.py"
	if cmp -s "$sd/strip_dep.py" "$LIBSYS_DIR/strip_dep.py"; then echo "FAIL: strip probe changed nothing"; exit 6; fi
	if python3 -I "$HERE/libsystem_strip_test.py" "$sd/strip_dep.py" > /dev/null 2>&1; then echo "FAIL: strip_dep weak-form probe not caught"; exit 6; fi
	echo "  ok: probe 'strip_dep accepts weak/reexport forms' caught"
	local m
	for m in "s/len(d) < 32/False/" "s/magic != 0xfeedfacf/False/" "s/size < 48 or //" "s/(20, 28, 36)/(20,)/" "s/(20, 28, 36)/(20, 28)/" "s/(20, 28, 36)/(28, 36)/" "s/not 24 <= nameoff < size/not nameoff < size/" "s/if end > len(d)/if False/" "s/size < 8 or //"; do
		sed "$m" "$LIBSYS_DIR/strip_dep.py" > "$sd/strip_dep.py"
		if cmp -s "$sd/strip_dep.py" "$LIBSYS_DIR/strip_dep.py"; then echo "FAIL: strip probe '$m' changed nothing"; exit 6; fi
		if python3 -I "$HERE/libsystem_strip_test.py" "$sd/strip_dep.py" > /dev/null 2>&1; then echo "FAIL: strip_dep probe '$m' not caught"; exit 6; fi
	done
	sed 's/d\[32:end\] = bytes(kept) + bytes(end - 32 - len(kept))/d[32:32 + len(kept)] = bytes(kept); del d[32 + len(kept):end]/' "$LIBSYS_DIR/strip_dep.py" > "$sd/strip_dep.py"
	if cmp -s "$sd/strip_dep.py" "$LIBSYS_DIR/strip_dep.py"; then echo "FAIL: strip size probe changed nothing"; exit 6; fi
	if python3 -I "$HERE/libsystem_strip_test.py" "$sd/strip_dep.py" > /dev/null 2>&1; then echo "FAIL: strip_dep shrinking-file probe not caught"; exit 6; fi
	echo "  ok: probes removing each strip_dep guard (and padding the freed space) caught"
	# the region assertions must fail on doctored listings
	local d="$OUT/libsystem/main" lo
	lo=$(sed -n 's/^launcher: span libsystem \(0x[0-9a-f]*\).*/\1/p' "$d/sleep.err")
	sed "s/^\[0x0*${lo#0x}-\(0x[0-9a-f]*\)) r-x/[0x0000010900000000-0x0000010900004000) r-x/" "$d/regions.txt" > "$d/regions_notext.txt"
	if python3 -I "$HERE/libsystem_regions.py" "$d/sleep.err" "$d/regions_notext.txt" "$d/lldb.out" > /dev/null 2>&1; then echo "FAIL: missing lib text region not caught"; exit 6; fi
	{ cat "$d/regions.txt"; echo "[0x0000010900000000-0x0000010900004000) r-x"; } > "$d/regions_extra.txt"
	if python3 -I "$HERE/libsystem_regions.py" "$d/sleep.err" "$d/regions_extra.txt" "$d/lldb.out" > /dev/null 2>&1; then echo "FAIL: foreign region in the window not caught"; exit 6; fi
	sed 's#^\(.*\)0x[0-9a-f]\{16\} /usr/lib/libSystem.B.dylib#\10x0000010840000000 /usr/lib/libSystem.B.dylib#' "$d/lldb.out" > "$d/lldb_hostmod.out"
	if python3 -I "$HERE/libsystem_regions.py" "$d/sleep.err" "$d/regions.txt" "$d/lldb_hostmod.out" > /dev/null 2>&1; then echo "FAIL: host module in the window not caught"; exit 6; fi
	grep -v '/usr/lib/libSystem.B.dylib' "$d/lldb.out" > "$d/lldb_nohost.out"
	if python3 -I "$HERE/libsystem_regions.py" "$d/sleep.err" "$d/regions.txt" "$d/lldb_nohost.out" > /dev/null 2>&1; then echo "FAIL: missing positive control not caught"; exit 6; fi
	echo "  ok: region assertions reject a missing lib text, a foreign region, a host module in the window and a missing positive control"
}

#!/bin/bash
# BSD pass-through calls of the private libSystem: differential against the host libSystem and
# per-stub mutation probes. Sourced by libsystem_run.sh (needs HERE, OUT, LIBSYS_DIR).
LIBSYS_EXPORTS="___error __exit _access _chdir _close _dup _dup2 _exit _fcntl _fstat _getcwd _getegid _geteuid _getgid _getpid _getppid _gettimeofday _getuid _ioctl _kill _lseek _lstat _mmap _mprotect _munmap _nanosleep _open _openat _pipe _pread _pwrite _read _sched_yield _stat _unlink _write dyld_stub_binder"

# libsys_bsd_build D: the guest (private libSystem) and the host-libSystem reference into D
libsys_bsd_build() {
	local d="$1"
	clang -arch arm64 -O1 -fno-stack-protector -ffreestanding -fno-builtin -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -Wl,-bind_at_load \
		-DLIBSYS_PRIVATE -L"$d/tbd" -lSystem "$HERE/libsystem_bsd.c" -o "$d/bsd" || return 1
	clang -arch arm64 -O1 -fno-builtin -w -Wl,-e,_main "$HERE/libsystem_bsd.c" -o "$d/bsd_ref" || return 1
	codesign -s - -f "$d/bsd" "$d/bsd_ref" 2> /dev/null || return 1
}

# bsd_run OUTPREFIX CMD...: fresh scratch dir as the last argument; stdout to PREFIX.out; rc printed
bsd_run() {
	local pre="$1" scr="$1.scratch"; shift
	rm -rf "$scr"; mkdir -p "$scr"; scr="$(cd "$scr" && pwd -P)"
	local rc=0
	(umask 022; exec perl -e 'alarm 5; exec @ARGV' "$@" "$scr") > "$pre.out" 2> "$pre.err" || rc=$?
	echo "$rc" > "$pre.rc"
	return 0
}

# bsd_compare D DYLIB PREFIX: guest under the launcher vs the host build; 0 if identical and clean
bsd_compare() {
	local d="$1" dylib="$2" p="$3"
	bsd_run "$p.ref" "$d/bsd_ref"
	bsd_run "$p.gst" "$d/launcher" "$d/bsd" "$dylib"
	[ "$(cat "$p.ref.rc")" = 0 ] || { echo "reference rc=$(cat "$p.ref.rc"): $(grep FAIL "$p.ref.out" | head -3 | tr '\n' ' ')"; return 1; }
	[ "$(cat "$p.gst.rc")" = 0 ] || { echo "guest rc=$(cat "$p.gst.rc"): $(grep FAIL "$p.gst.out" | head -3 | tr '\n' ' ') $(head -c 200 "$p.gst.err")"; return 1; }
	cmp -s "$p.ref.out" "$p.gst.out" || { echo "stdout differs: $(diff "$p.ref.out" "$p.gst.out" | head -4 | tr '\n' ' ')"; return 1; }
	! grep -q FAIL "$p.gst.out" || { echo "guest reported FAIL"; return 1; }
	[ "$(wc -l < "$p.gst.out")" -ge 130 ] || { echo "guest printed too few checks"; return 1; }
	return 0
}

# bsd_probe NAME SRC_FILE SED_EXPR: mutate the dylib source, rebuild only the dylib, the check must fail
bsd_probe() {
	local name="$1" file="$2" expr="$3" src="$OUT/libsystem/bsdsrc_$1" d="$OUT/libsystem/main"
	rm -rf "$src"; cp -R "$LIBSYS_DIR" "$src"
	sed -i '' -e "$expr" "$src/$file"
	if cmp -s "$LIBSYS_DIR/$file" "$src/$file"; then echo "FAIL: bsd probe $name changed nothing"; exit 6; fi
	mkdir -p "$OUT/libsystem/bsdp_$name"
	if ! "$src/build.sh" "$src" "$OUT/libsystem/bsdp_$name" > "$OUT/libsystem/bsdp_$name.build" 2>&1 || [ ! -s "$OUT/libsystem/bsdp_$name/libSystem.B.dylib" ]; then
		echo "FAIL: bsd probe $name did not build (probe error, not a catch)"; exit 6
	fi
	if bsd_compare "$d" "$OUT/libsystem/bsdp_$name/libSystem.B.dylib" "$OUT/libsystem/bsdp_$name/run" > "$OUT/libsystem/bsdp_$name.msg" 2>&1; then
		echo "FAIL: bsd probe $name was not caught"; exit 6
	fi
}

run_libsystem_bsd() {
	local d="$OUT/libsystem/main" st
	echo "== BSD calls: differential, guest vs host libSystem (stdout and exit status), errors included"
	local tbd_syms; tbd_syms="$(sed -n '/symbols:/,/\]/p' "$LIBSYS_DIR/libSystem.tbd" | tr -d ' \n' | sed 's/symbols:\[//; s/\]//' | tr ',' '\n' | LC_ALL=C sort | tr '\n' ' ')"
	[ "$tbd_syms" = "$(echo "$LIBSYS_EXPORTS" | tr ' ' '\n' | grep -v '^dyld_stub_binder$' | tr '\n' ' ')" ] || { echo "FAIL: libSystem.tbd export list differs from the dylib export set"; exit 5; }
	bsd_compare "$d" "$d/libSystem.B.dylib" "$d/bsd" || { echo "FAIL: BSD differential"; exit 4; }
	echo "  ok: $(wc -l < "$d/bsd.gst.out" | tr -d ' ') lines identical to the host build, rc 0; .tbd list equals the dylib exports"
	grep -q '^mode = 33156$' "$d/bsd.gst.out" || { echo "FAIL: O_CREAT mode 0604 (33156) not seen: variadic mode argument lost"; exit 4; }

	echo "== BSD calls: mutation probes (each must be caught)"
	# every pass-through stub: wrong syscall number
	local n
	for n in read open openat close unlink chdir getuid geteuid access kill getppid dup getegid getgid ioctl munmap mprotect dup2 fcntl \
		gettimeofday pread pwrite lseek stat fstat lstat; do
		bsd_probe "num_$n" libsystem.s "s/^\(STUB[VC]* $n, \)[0-9]*/\\1999/"
	done
	# gap: the kill POSIX constant (x2 = 1) has no observable effect with signal 0, so no probe
	bsd_probe mmap_number libsystem.s 's/mov x16, #197/mov x16, #999/'
	bsd_probe mmap_len0 libsystem.s 's/cbnz x1, 1f/nop/'
	bsd_probe mmap_offset libsystem.s 's/^\tmov x16, #197/\tmov x5, #0\n\tmov x16, #197/'
	bsd_probe mmap_unix03 libsystem.s 's/^1:\torr w3, w3, #0x40000/1:\tnop/'
	bsd_probe mmap_len32 libsystem.s 's/^\tmov x16, #197/\tmov w1, w1\n\tmov x16, #197/'
	bsd_probe sched_yield_ret libsystem.s '/^_sched_yield:/,/ret/ { /svc/,/ret/ s/mov x0, #0/mov x0, #1/; }'
	bsd_probe getcwd_null libsystem.s '/^_getcwd:/ { n; s/cbz x0, Lgetcwd_inval/nop/; }'
	bsd_probe pipe_number libsystem.s 's/mov x16, #42/mov x16, #999/'
	bsd_probe pipe_second_fd libsystem.s 's/stp w0, w1, \[x2\]/stp w0, w0, [x2]/'
	bsd_probe sched_yield_trap libsystem.s 's/mov x16, #-59/mov x16, #-999/'
	# variadic third argument read from the wrong place
	for n in open fcntl ioctl; do bsd_probe "va_$n" libsystem.s "s/^\(STUBV $n, [0-9]*, \)x2/\\1x9/"; done
	bsd_probe va_openat libsystem.s 's/^\(STUBV openat, [0-9]*, \)x3/\1x9/'
	bsd_probe gtod_arg3 libsystem.s 's/^STUBC gettimeofday, 116, x2, 0/STUBC gettimeofday, 116, x2, 1/'
	# getcwd: each of its syscalls and its bounds
	bsd_probe getcwd_open libsystem.s '/^_getcwd:/,/^Lgetcwd_inval/ s/mov x16, #5$/mov x16, #999/'
	bsd_probe getcwd_getpath libsystem.s '/^_getcwd:/,/^Lgetcwd_inval/ s/mov x1, #50/mov x1, #9999/'
	bsd_probe getcwd_close libsystem.s '/^_getcwd:/,/^Lgetcwd_inval/ s/mov x16, #6$/mov x16, #999/'
	bsd_probe getcwd_size0 libsystem.s 's/cbz x1, Lgetcwd_inval/nop/'
	bsd_probe getcwd_range libsystem.s 's/b.hi Lgetcwd_range/b.hs Lgetcwd_range/'
	bsd_probe getcwd_errno libsystem.s 's/mov x0, #34/mov x0, #12/'
	bsd_probe getcwd_nocopy libsystem.s 's/strb w4, \[x19, x3\]/nop/'
	bsd_probe carry_ignored libsystem.s 's/b.cs Lseterr/b.cc Lseterr/'
	bsd_probe errno_not_stored libsystem.s 's/str w0, \[x1\]/str wzr, [x1]/'
	echo "  ok: all BSD probes caught"
}

#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# ppc guests on our private ppc libSystem through Dolphin's PPC cores on native arm64 (toolchain: tests/mldr/macos/probes/toolchain/run.sh, BUILD_GCC=1).
# Env: OUT, PPC_OUT, PPC_PREFIX, JOBS, CORES, DOLPHIN_PPC_SRC; probes.py sets PPCG_HOST_SRC, PPCG_MLDR_DIR, SRC_DIR (scratch copies).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/ppcguest}"
PPC_OUT="${PPC_OUT:-$REPO/build-macos/ppc}"
PPC_PREFIX="${PPC_PREFIX:-$REPO/build-macos/toolchain/prefix}"
SRC="${SRC_DIR:-$HERE}"
CORES="${CORES:-interpreter cached jit}"
T=powerpc-apple-darwin8
. "$HERE/../../../../src/startup/mldr/macos/host/host_arch.sh"
require_host_arch arm64 "ppc guests run on the arm64-host Dolphin build"
for t in cmake ninja python3 perl lldb; do command -v "$t" >/dev/null || { echo "FAIL: $t not found"; exit 2; }; done
for t in gcc as ld nm dyldinfo; do [ -x "$PPC_PREFIX/bin/$T-$t" ] || { echo "FAIL: $PPC_PREFIX/bin/$T-$t missing (tests/mldr/macos/probes/toolchain/run.sh with BUILD_GCC=1, or set PPC_PREFIX)"; exit 2; }; done
export PATH="$PPC_PREFIX/bin:$PATH"
mkdir -p "$OUT"
fail() { echo "FAIL: $*"; exit 4; }
CHILD=""; trap '[ -n "$CHILD" ] && kill "$CHILD" 2>/dev/null || true' EXIT

echo "===== ppc guest on our libSystem (arm64 host, Dolphin PPC cores)"
env BUILD_ONLY=1 OUT="$PPC_OUT" PPC_EXTRA_TARGETS=ppcg_host PPCG_HOST_SRC="${PPCG_HOST_SRC:-$HERE/ppcg_host.c}" PPCG_MLDR_DIR="${PPCG_MLDR_DIR:-$HERE/../../../../src/startup/mldr/macos}" \
	JOBS="${JOBS:-4}" "$HERE/../../../../src/startup/mldr/emu/ppc/macos/run.sh" > "$OUT/host.log" 2>&1 || { tail -30 "$OUT/host.log"; exit 1; }
HOST="$PPC_OUT/build/ppcg_host"

# ld64 for ppc cannot emit stubs together with compressed dyld info (it asserts), so everything is linked at 10.6 and
# the guests call libSystem through bound data pointers (sys_ppc.h).
L="$OUT/lib"; G="$OUT/g"; mkdir -p "$L" "$G" # outputs are overwritten, never deleted
as() { "$T-as" -arch ppc "$@"; }
ld() { "$T-ld" -arch ppc -macosx_version_min 10.6 "$@"; }
as -o "$L/libsystem.o" "$SRC/libsystem_ppc.s"
as -o "$L/libsystem_exit.o" "$SRC/libsystem_exit_ppc.s"
ld -dylib -install_name /usr/lib/libSystem.B.dylib -o "$L/libSystem.B.dylib" "$L/libsystem.o" "$L/libsystem_exit.o"
ld -dylib -install_name /usr/lib/libother.dylib -o "$L/libother.dylib" "$L/libsystem.o" "$L/libsystem_exit.o"
LIB="$L/libSystem.B.dylib"
as -o "$G/crt.o" "$SRC/crt_ppc.s"
cc() { "$T-gcc" -c -O1 -Wall -Werror -ffreestanding -fno-builtin -fno-stack-protector -I"$SRC" -I"$HERE/.." "$1" -o "$2"; }
for g in hello io neg stale winloop fixedwalk machvm; do
	gsrc="$SRC/$g.c"; case "$g" in stale|winloop|fixedwalk|machvm) gsrc="$HERE/../$g.c" ;; esac
	cc "$gsrc" "$G/$g.o"
	ld -e start -pagezero_size 0x4000 -o "$G/$g" "$G/crt.o" "$G/$g.o" "$LIB"
done
ld -e start -pagezero_size 0x20000000 -o "$G/winloop_hi" "$G/crt.o" "$G/winloop.o" "$LIB" # the executable sits at the start of the mmap area
ld -e start -pagezero_size 0x4000 -o "$G/hello_other" "$G/crt.o" "$G/hello.o" "$L/libother.dylib"
BSDF=(-DNARROW -DNO_MMAP_SHARED -DNO_BTIME) # the ppc harness has no shared maps and the ppc struct stat no birth time
"$T-gcc" -c -O1 -w -ffreestanding -fno-builtin -fno-stack-protector -I"$HERE/.." "${BSDF[@]}" -DIMPORT_PTRS -DLIBSYS_PRIVATE "$HERE/../libsystem_bsd.c" -o "$G/bsd.o"
ld -e start -pagezero_size 0x4000 -o "$G/bsd" "$G/crt.o" "$G/bsd.o" "$LIB"
clang -arch arm64 -O1 -fno-builtin -w "${BSDF[@]}" -Wl,-e,_main "$HERE/../libsystem_bsd.c" -o "$G/bsd_ref"; codesign -s - -f "$G/bsd_ref" 2> /dev/null
printf 'file content\n' > "$OUT/in.txt"
# distinctive stat fields: size 4 GiB + 10 (a sparse file; blocks differ), mtime 2002 < atime 2003 < ctime now, user flag, mode 0640
printf 'fixture 10' > "$OUT/fx.txt"; truncate -s 4294967306 "$OUT/fx.txt"; chmod 0640 "$OUT/fx.txt"; touch -t 200101020304.05 "$OUT/fx.txt"; touch -m -t 200202030405.06 "$OUT/fx.txt"
touch -a -t 200303040506.07 "$OUT/fx.txt"; chflags hidden "$OUT/fx.txt"; chgrp "$(id -g)" "$OUT/fx.txt" # a non-zero gid
bsd_scratch() { rm -rf "$1"; mkdir -p "$1"; (cd "$1" && pwd -P); }
rr=0; (umask 022; perl -e 'alarm 25; exec @ARGV' "$G/bsd_ref" "$(bsd_scratch "$OUT/bsd_ref.dir")" "$OUT/fx.txt" /dev/null > "$OUT/bsd_ref.out" 2> /dev/null) || rr=$?
[ "$rr" = 0 ] || fail "bsd reference rc=$rr: $(grep FAIL "$OUT/bsd_ref.out" | head -3 | tr '\n' ' ')"
python3 -I -c "import sys; open(sys.argv[1], 'wb').write(b'A' * 4096 + b'B' * 4096)" "$OUT/big.bin"
python3 -I "$HERE/ppcmutate.py" data_ro "$G/neg" "$G/neg_ro"

echo "== link-time facts"
fact() { python3 -I "$HERE/machofacts.py" "$1" | sed -n "s/^$2=//p"; }
for f in "$LIB" "$G/hello" "$G/io" "$G/neg"; do
	[ "$(fact "$f" cputype)" = 18 ] && [ "$(fact "$f" dyld_info_only)" = 1 ] && [ "$(fact "$f" classic_dyld_info)" = 0 ] || fail "$f: not a ppc image with compressed dyld info"
done
[ "$(fact "$LIB" filetype)" = 6 ] && [ "$(fact "$LIB" id)" = /usr/lib/libSystem.B.dylib ] && [ -z "$(fact "$LIB" deps)" ] || fail "libSystem: install name or dependencies"
for g in hello io neg; do [ "$(fact "$G/$g" deps)" = /usr/lib/libSystem.B.dylib ] && [ "$(fact "$G/$g" filetype)" = 2 ] || fail "$g must depend only on /usr/lib/libSystem.B.dylib"; done
want="___error __exit _access _chdir _close _dup _dup2 _exit _fcntl _fstat _ftruncate _getcwd _getegid _getentropy _geteuid _getgid _getpid _getppid _gettimeofday _getuid _ioctl _issetugid _kill _lseek _lstat _mach_msg _mach_port_allocate _mach_port_deallocate _mach_port_insert_right _mach_port_mod_refs _mach_reply_port _mach_task_self _mkdir _mmap _mprotect _munmap _nanosleep _open _openat _pipe _pread _pwrite _read _readlink _readv _rename _rmdir _sched_yield _stat _umask _unlink _vm_allocate _vm_deallocate _write _writev "
[ "$("$T-nm" -gU "$LIB" | awk '{print $3}' | sort | tr '\n' ' ')" = "$want" ] || { "$T-nm" -gU "$LIB"; fail "export set differs"; }
[ -z "$("$T-nm" -u "$LIB")" ] || fail "private libSystem has undefined symbols"
[ "$("$T-dyldinfo" -bind "$G/hello" | grep -c ' libSystem  ')" = 13 ] || fail "hello must bind all 13 exports"
ops="$("$T-dyldinfo" -opcodes "$G/neg")$("$T-dyldinfo" -opcodes "$LIB")" # the run tests below only mean something if ld64 really emitted these forms
for op in DO_BIND_ULEB_TIMES_SKIPPING_ULEB DO_BIND_ADD_ADDR_IMM_SCALED REBASE_OPCODE_DO_REBASE_IMM_TIMES\(3\) REBASE_OPCODE_DO_REBASE_ADD_ADDR_ULEB; do
	grep -q "$op" <<<"$ops" || fail "ld64 did not emit $op: the stream tests would not cover it"
done
echo "  ok: ppc big-endian images with LC_DYLD_INFO_ONLY; guests depend only on /usr/lib/libSystem.B.dylib; exactly 55 exports, no imports; runs, skips and scaled gaps in both streams"

# run NAME ARGS...: guest under the harness; stdin is in.txt, stdout to $OUT/o.out, stderr to $OUT/o.err, status in $rc
run() { rc=0; perl -e 'alarm 25; exec @ARGV' "$HOST" --libsystem "$LIB" "$@" > "$OUT/o.out" 2> "$OUT/o.err" < "$OUT/in.txt" || rc=$?; }
for core in $CORES; do
export DARLING_PPC_CORE="$core" DARWIN_PPC_INTERPRETED_HITS=0
echo "===== core $core"
echo "== hello: through our dylib, native arm64, no Rosetta"
for args in "0" "7" "0 0"; do
	# shellcheck disable=SC2086
	run "$G/hello" $args
	exp="${args%% *}"
	[ "$rc" = "$exp" ] || fail "$core hello '$args': rc=$rc want $exp: $(tail -2 "$OUT/o.err")"
	[ "$(cat "$OUT/o.out")" = "hello from the ppc guest" ] || fail "$core hello '$args': stdout '$(cat "$OUT/o.out")'"
done
run "$G/hello" ebadf; [ "$rc" = 9 ] || fail "$core hello ebadf: rc=$rc, want EBADF (9) through CR0.SO and errno"
grep -q '^ppcg_host: host arch=arm64 rosetta_translated=0 ' "$OUT/o.err" || fail "$core: not native arm64: $(head -1 "$OUT/o.err")"
if [ "$core" != interpreter ]; then
	blocks="$(sed -n 's/^ppcg_host: translated_blocks=\([0-9]*\) .*/\1/p' "$OUT/o.err")"
	{ [ "${blocks:-0}" -gt 0 ] 2>/dev/null; } || fail "$core: translated_blocks=${blocks:-none}"
	echo "  $core: translated_blocks=$blocks"
fi
! grep -q "failed to start" "$OUT/o.err" || fail "$core: the engine fell back to the interpreter"
ms=$(perl -MTime::HiRes=time -e '$t = time; system(@ARGV); open($o, ">&=3"); printf $o "%d", (time - $t) * 1000' \
	"$HOST" --libsystem "$LIB" "$G/neg" sleep 500 3>&1 > /dev/null 2> /dev/null)
{ [ "$ms" -ge 400 ] && [ "$ms" -le 3000 ]; } || fail "$core: sleep of 0.5 s took $ms ms (want 400 to 3000)"
run "$G/neg" sleep 5; [ "$rc" = 0 ] && grep -q "sleep: done" "$OUT/o.err" || fail "$core nanosleep checks: rc=$rc"
echo "  ok: hello prints, exits 0 and 7, EBADF through CR0.SO and errno, nanosleep via select (EINVAL for nsec >= 1e9)"

echo "== io guest: open/read/write/lseek/close, mmap, start vector"
rm -f "$OUT/out.txt"
run "$G/io" "$OUT/in.txt" "$OUT/out.txt"
[ "$rc" = 0 ] || fail "$core io rc=$rc: $(tail -2 "$OUT/o.err")"
[ "$(cat "$OUT/o.out")" = "$(printf 'table-0 table-1\nfile content\nio ok')" ] || fail "$core io stdout: $(cat "$OUT/o.out")"
[ "$(cat "$OUT/out.txt")" = "written by guest" ] && [ "$(stat -f %Lp "$OUT/out.txt")" = 600 ] || fail "$core io output file wrong"
echo "  ok: io guest exits 0, stdout and the file it wrote are exact"

echo "== translated code the guest replaces, rewrites or takes away: the new bytes must run, not the old translation"
for v in A B E G H I N V; do # A: munmap and a fixed vm_allocate (MAP_FIXED is refused here); the others as on x86
	run "$G/stale" $v "$OUT/stale.bin"
	[ "$rc" = 12 ] || fail "$core stale $v: rc=$rc (11 means the old translation ran): $(tail -2 "$OUT/o.err")"
done
for v in C D; do # munmap, vm_deallocate: calling the page must fault (not F: a 4K NONE page inside a readable 16K host page stays readable here)
	run "$G/stale" $v
	[ "$rc" = 70 ] || fail "$core stale $v: rc=$rc: $(tail -2 "$OUT/o.err")"
done
echo "  ok: stale A, B, E, G, H, I, N, V run the new code; C and D fault (no host hook: Dolphin verifies blocks at entry)"

echo "== window allocator: freed ranges are reused, and a range the guest placed is never handed out"
run "$G/winloop"
[ "$rc" = 0 ] || fail "$core winloop: rc=$rc (97: a map failed, the round is on stderr): $(tail -2 "$OUT/o.err")"
run "$G/winloop_hi"
[ "$rc" = 0 ] || fail "$core winloop_hi (image at 0x20000000, inside the mmap area): rc=$rc: $(tail -2 "$OUT/o.err")"
run "$G/fixedwalk"
[ "$rc" = 0 ] || fail "$core fixedwalk: rc=$rc (92: a map failed, 93: a map returned the placed page): $(tail -2 "$OUT/o.err")"
run "$G/machvm"
[ "$rc" = 0 ] || fail "$core machvm: rc=$rc (10 + step; 13: mmap overlapped vm_allocate, 15: freed range not reused, 19: a fixed vm_allocate page was handed out): $(tail -2 "$OUT/o.err")"
echo "  ok: 1400 x 1 MiB map and unmap in a 1.25 GiB area; 70000 maps around a fixed vm_allocate page; vm_allocate and mmap share the area"

echo "== BSD calls: libsystem_bsd.c on this libSystem vs the same source on the arm64 host libSystem (stdout, status)"
um="$(umask)"; umask 022; run "$G/bsd" "$(bsd_scratch "$OUT/bsd_gst.dir")" "$OUT/fx.txt" /dev/null; umask "$um"; cp "$OUT/o.out" "$OUT/bsd_gst.out"
[ "$rc" = 0 ] || fail "$core bsd guest rc=$rc: $(grep FAIL "$OUT/bsd_gst.out" | head -3 | tr '\n' ' ') $(tail -2 "$OUT/o.err")"
cmp -s "$OUT/bsd_ref.out" "$OUT/bsd_gst.out" || fail "$core bsd stdout differs: $(diff "$OUT/bsd_ref.out" "$OUT/bsd_gst.out" | head -4 | tr '\n' ' ')"
! grep -q FAIL "$OUT/bsd_gst.out" && [ "$(wc -l < "$OUT/bsd_gst.out")" -ge 150 ] && grep -q '^mode = 33156$' "$OUT/bsd_gst.out" || fail "$core bsd guest printed too few checks, or lost the variadic mode"
grep -q '^fx rdev = [1-9]' "$OUT/bsd_gst.out" && grep -q '^fx atime = 1046' "$OUT/bsd_gst.out" && grep -q '^fx gid = [1-9]' "$OUT/bsd_gst.out" || fail "the stat fixture fields are not distinctive"
echo "  ok: $(wc -l < "$OUT/bsd_gst.out" | tr -d ' ') lines identical to the arm64 reference, rc 0 (big-endian structs, 64-bit off_t pairs, pipe in r3:r4, every field of the 96-byte stat)"

echo "== negative controls: loud failure, harness status 70"
neg() { # name, expected stderr substring, harness args...
	local name="$1" want="$2"; shift 2
	rc=0; perl -e 'alarm 25; exec @ARGV' "$HOST" "$@" > "$OUT/o.out" 2> "$OUT/o.err" < /dev/null || rc=$?
	{ [ "$rc" = 70 ] && grep -qF -- "$want" "$OUT/o.err" && [ ! -s "$OUT/o.out" ]; } || fail "$core $name: rc=$rc stderr=$(tail -2 "$OUT/o.err")"
}
nm_expect() { # mode, rc, stderr substring; stdout must stay empty
	local mode="$1" erc="$2" want="$3"
	run "$G/neg" "$mode"
	{ [ "$rc" = "$erc" ] && [ ! -s "$OUT/o.out" ] && grep -qF -- "$want" "$OUT/o.err"; } || fail "$core guest '$mode': rc=$rc (want $erc) stdout=$(wc -c < "$OUT/o.out") stderr=$(tail -2 "$OUT/o.err")"
}
nm_expect badsys 70 "unsupported guest syscall 32767 at pc"
nm_expect machtrap 70 "unsupported guest syscall 4294967197"
nm_expect select_fds 70 "unsupported guest select"
nm_expect farptr 70 "guest address range 0xfffffff0+0x20 is outside the guest window"
nm_expect hugeread 70 "outside the guest window"
nm_expect exit70 70 "guest exit status 70 is out of range or reserved"
nm_expect exit256 70 "guest exit status 256 is out of range or reserved"
nm_expect nullderef 70 "guest exception"
nm_expect ret5 5 ""
nm_expect unmapped 14 "unmapped: EFAULT"
nm_expect hole 14 "hole: EFAULT" # write from an unmapped 4K page that shares a populated host page: EFAULT, nothing written
nm_expect so 0 "so: ok"
for k in 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15; do # the start vector must be 16-byte aligned whatever the string lengths are
	run "$G/neg" stackalign "$(printf '%*s' "$k" '' | tr ' ' x)"
	{ [ "$rc" = 0 ] && grep -q "stackalign: ok" "$OUT/o.err"; } || fail "$core stackalign with $k extra bytes: rc=$rc"
done
nm_expect errno0 0 "errno0: ok"
nm_expect mmaplen0 22 "mmaplen0: EINVAL"
nm_expect unalign 0 "unalign: ok"
nm_expect openhole 14 "openhole: EFAULT"
nm_expect selecthole 14 "selecthole: EFAULT"
PPCG_ENV_PROBE=zebra run "$G/neg" env; { [ "$rc" = 0 ] && grep -q "env: ok" "$OUT/o.err"; } || fail "$core guest does not see the host environment: rc=$rc"
run "$G/neg" mmapoff "$OUT/big.bin"; { [ "$rc" = 0 ] && grep -q "mmapoff: ok" "$OUT/o.err"; } || fail "$core mmap at file offset 4096: rc=$rc"
run "$G/neg" tables; { [ "$rc" = 0 ] && [ "$(wc -c < "$OUT/o.out" | tr -d ' ')" = 12 ]; } || fail "$core bind runs: rc=$rc stdout=$(wc -c < "$OUT/o.out") bytes"
rc=0; perl -e 'alarm 25; exec @ARGV' "$HOST" --libsystem "$LIB" "$G/neg" write0 > /dev/null 2> "$OUT/o.err" 0<> /dev/null || rc=$?
{ [ "$rc" = 9 ] && grep -q "write0: EBADF" "$OUT/o.err"; } || fail "$core write to fd 0 (a writable file here) must be EBADF: rc=$rc"
: > "$OUT/rw.txt"; rc=0; perl -e 'alarm 25; exec @ARGV' "$HOST" --libsystem "$LIB" "$G/neg" read1 1<> "$OUT/rw.txt" 2> "$OUT/o.err" < /dev/null || rc=$?
{ [ "$rc" = 9 ] && grep -q "read1: EBADF" "$OUT/o.err"; } || fail "$core read from fd 1 (open read-write here) must be EBADF: rc=$rc"
run "$G/neg" rodata; [ "$rc" = 0 ] || fail "$core rodata on the plain image: rc=$rc"
run "$G/neg_ro" rodata; [ "$rc" = 14 ] || fail "$core read() into an SG_READ_ONLY segment must be EFAULT: rc=$rc"
nm_expect wx 13 "wx: EACCES"
nm_expect badflags 22 "badflags: EINVAL"
nm_expect closestdio 9 "closestdio: EBADF"
nm_expect zerolen 0 "zerolen: ok"
nm_expect mprot0 0 "mprot0: ok"
nm_expect killother 1 "killother: EPERM"
nm_expect killposix 70 "unsupported guest kill without POSIX semantics"
nm_expect ioctl_unlisted 70 "unsupported guest ioctl 0x20007401"
nm_expect fcntl_unlisted 70 "unsupported guest fcntl command 8"
nm_expect gtod3 70 "unsupported guest gettimeofday with a third argument"
nm_expect setflstdio 9 "setflstdio: EBADF"
ln -sf /dev/fd/1 "$OUT/devlink"
mkchain() { # prefix hops target: prefix1 -> prefix2 -> ... -> target
	local i
	for ((i = $2; i >= 1; i--)); do ln -sf "$([ "$i" = "$2" ] && echo "$3" || echo "$1$((i + 1))")" "$OUT/$1$i"; done
}
mkchain devc3_ 3 /dev/fd/1; mkchain devc9_ 9 /dev/fd/1; mkchain okc3_ 3 "$OUT/in.txt"; mkchain dang9_ 9 /dev/fd/77
mkdir -p "$OUT/rel/a/b"; up=$(printf '../%.0s' $(seq "$(cd "$OUT/rel" && pwd -P | tr -cd / | wc -c)")); ln -sf "${up}dev/fd/77" "$OUT/rel/dang" # fd 77 is not open: the link dangles, so only its relative target decides
run "$G/neg" devfd "$OUT/devlink" "$OUT/devc3_1" "$OUT/devc9_1" "$OUT/okc3_1" "$OUT/rel/dang" "$OUT/rel/a/b" "$OUT/dang9_1"; { [ "$rc" = 13 ] && grep -q "devfd: EACCES" "$OUT/o.err"; } || fail "$core /dev/fd entries must be EACCES: rc=$rc"
nm_expect pipefail 24 "pipefail: EMFILE"
nm_expect getcwdfit 0 "getcwdfit: ok"
if [ "$(stat -f %i /usr/bin/true)" -gt 4294967295 ]; then # EOVERFLOW (84) for an inode the 96-byte struct cannot hold
	run "$G/neg" statbig /usr/bin/true; { [ "$rc" = 84 ] && grep -q "statbig: EOVERFLOW" "$OUT/o.err"; } || fail "$core stat of a 64-bit inode must be EOVERFLOW: rc=$rc"
fi
nm_expect stdioflags 9 "stdioflags: EBADF"
nm_expect stathole 14 "stathole: EFAULT"
nm_expect statsize 0 "statsize: ok"
nm_expect gtodhole 14 "gtodhole: EFAULT"
nm_expect gtodzone 0 "ppcg_host: guest thread slot 8 = 0x0"
grep -F "slot 8 = " "$OUT/o.err"
nm_expect preadhole 14 "preadhole: EFAULT"
run "$G/neg" dup2stdio "$OUT/in.txt"; { [ "$rc" = 9 ] && grep -q "dup2stdio: EBADF" "$OUT/o.err"; } || fail "$core dup2 onto a stdio fd must be EBADF: rc=$rc"
run "$G/neg" pread_hi "$OUT/in.txt"; { [ "$rc" = 0 ] && grep -q "pread_hi: ok" "$OUT/o.err"; } || fail "$core pread at an offset above 4 GiB: rc=$rc"
ln -sf in.txt "$OUT/link.txt"
run "$G/neg" symlink "$OUT/link.txt"; { [ "$rc" = 0 ] && grep -q "symlink: ok" "$OUT/o.err"; } || fail "$core lstat sees the link, stat the file: rc=$rc"
rc=0; perl -e 'alarm 25; exec @ARGV' "$HOST" --libsystem "$LIB" "$G/neg" dup2host "$OUT/in.txt" > /dev/null 2> "$OUT/o.err" 3> "$OUT/fd3" || rc=$?
{ [ "$rc" = 9 ] && [ ! -s "$OUT/fd3" ] && grep -q "dup2host: EBADF" "$OUT/o.err"; } || fail "$core dup2 onto an inherited host fd must be EBADF for the guest: rc=$rc"
rc=0; perl -e 'alarm 25; exec @ARGV' "$HOST" --libsystem "$LIB" "$G/neg" openatfd3 > /dev/null 2> "$OUT/o.err" 3< "$OUT" || rc=$?
{ [ "$rc" = 9 ] && grep -q "openatfd3: EBADF" "$OUT/o.err"; } || fail "$core openat relative to an inherited host directory fd must be EBADF: rc=$rc"
rc=0; perl -e 'alarm 25; exec @ARGV' "$HOST" --libsystem "$LIB" "$G/neg" fstatfd3 > /dev/null 2> "$OUT/o.err" 3< "$OUT/in.txt" || rc=$?
{ [ "$rc" = 9 ] && grep -q "fstatfd3: EBADF" "$OUT/o.err"; } || fail "$core fstat of an inherited host fd must be EBADF for the guest: rc=$rc"
rc=0; perl -e 'alarm 25; exec @ARGV' "$HOST" --libsystem "$LIB" "$G/neg" fd3 > /dev/null 2> "$OUT/o.err" 3> "$OUT/fd3" || rc=$?
{ [ "$rc" = 9 ] && [ ! -s "$OUT/fd3" ] && grep -q "fd3: EBADF" "$OUT/o.err"; } || fail "$core fd 3 inherited from the host must be EBADF for the guest: rc=$rc size=$(wc -c < "$OUT/fd3")"
rc=0; perl -e 'alarm 25; exec @ARGV' "$HOST" --libsystem "$LIB" "$G/neg" mmapfd3 > /dev/null 2> "$OUT/o.err" 3< "$OUT/in.txt" || rc=$?
{ [ "$rc" = 9 ] && grep -q "mmapfd3: EBADF" "$OUT/o.err"; } || fail "$core mmap of an inherited host fd must be EBADF for the guest: rc=$rc"
neg "binder told a dylib with another install name" "bind ordinal names a dylib that is not loaded" --libsystem "$L/libother.dylib" "$G/hello"
neg "wrong dylib path" "cannot open --libsystem" --libsystem "$L/nonexistent.dylib" "$G/hello"
neg "no --libsystem for a dependent guest" "no mapping for dependency /usr/lib/libSystem.B.dylib" "$G/hello"
neg "dependency without a table entry" "no mapping for dependency /usr/lib/libother.dylib" --libsystem "$LIB" "$G/hello_other"
neg "--alarm 0" "--alarm wants 1 to 3600 seconds" --alarm 0 "$G/hello"
python3 -I - "$G" <<'EOF'
import struct, sys
g = sys.argv[1]
d = open(g + "/hello", "rb").read()
open(g + "/bad_symbol", "wb").write(d.replace(b"_write\0", b"_wrote\0"))      # bind of a name the dylib does not export
open(g + "/le_magic", "wb").write(b"\xce\xfa\xed\xfe" + d[4:])                 # a little-endian header
open(g + "/bad_cpu", "wb").write(d[:4] + struct.pack(">I", 7) + d[8:])         # i386
open(g + "/trunc", "wb").write(d[:200])
open(g + "/bad_thread", "wb").write(d.replace(struct.pack(">II", 1, 40), struct.pack(">II", 1, 39)))
EOF
for spec in "bind_size_14:bind opcode stream ends without DONE" "bind_size_12:bind opcode stream ends without DONE" "bind_size_6:bind opcode stream truncated in symbol name"; do
	python3 -I "$HERE/ppcmutate.py" "${spec%%:*}" "$G/hello" "$G/mut_${spec%%:*}"
	neg "ppc ${spec%%:*}" "${spec#*:}" --libsystem "$LIB" "$G/mut_${spec%%:*}"
done
python3 -I "$HERE/ppcmutate.py" bind_size_15 "$G/hello" "$G/mut_bind_size_15" # cut exactly after the first DO_BIND: accepted, the guest then dies on its unbound imports
run "$G/mut_bind_size_15"; { [ "$rc" = 70 ] && grep -q "guest exception" "$OUT/o.err" && ! grep -q "without DONE" "$OUT/o.err"; } || fail "$core bind stream cut at an action boundary: rc=$rc $(tail -1 "$OUT/o.err")"
python3 -I "$HERE/ppcmutate.py" rebase_size_3 "$LIB" "$G/lib_cut.dylib"
python3 -I "$HERE/ppcmutate.py" rebase_type "$LIB" "$G/lib_type.dylib"
python3 -I "$HERE/ppcmutate.py" rebase_midstate "$LIB" "$G/lib_mid.dylib"
neg "rebase stream of 4k bytes ending mid-state" "rebase opcode stream ends without DONE" --libsystem "$G/lib_mid.dylib" "$G/hello"
python3 -I "$HERE/ppcmutate.py" thread_short "$G/hello" "$G/thread_short"
neg "rebase stream cut after SET_SEGMENT" "rebase opcode stream ends without DONE" --libsystem "$G/lib_cut.dylib" "$G/hello"
neg "rebase type is not pointer" "rebase type is not pointer" --libsystem "$G/lib_type.dylib" "$G/hello"
neg "LC_UNIXTHREAD shorter than its state" "bad LC_UNIXTHREAD" --libsystem "$LIB" "$G/thread_short"
neg "bind of a symbol the dylib lacks" "bind symbol not found" --libsystem "$LIB" "$G/bad_symbol"
# le_magic and bad_cpu share the mapper's one message for a wrong magic or cputype: the pair pins both checks only together
neg "little-endian header in the ppc row" "not a Mach-O for this architecture" --libsystem "$LIB" "$G/le_magic"
neg "other cputype" "not a Mach-O for this architecture" --libsystem "$LIB" "$G/bad_cpu"
neg "truncated image" "load commands exceed header buffer" --libsystem "$LIB" "$G/trunc"
neg "wrong thread state size" "bad LC_UNIXTHREAD" --libsystem "$LIB" "$G/bad_thread"
python3 -I "$HERE/fatcraft.py" "$G/hello" "$G/fat_ppc" ppc
python3 -I "$HERE/fatcraft.py" "$G/hello" "$G/fat_other" other
neg "fat file without a ppc slice" "no matching fat slice" --libsystem "$LIB" "$G/fat_other"
run "$G/fat_ppc"; { [ "$rc" = 0 ] && [ "$(cat "$OUT/o.out")" = "hello from the ppc guest" ]; } || fail "$core fat file with a ppc slice: rc=$rc"
echo "  ok: all negatives, and the fat ppc slice runs"
done
unset DARLING_PPC_CORE DARWIN_PPC_INTERPRETED_HITS

# lldb attaches only in Developer Mode; without it the attach can open a password dialog, so it is not started.
if ! DevToolsSecurity -status 2>&1 | grep -q 'currently enabled'; then
	echo "  SKIPPED: region check (lldb): Developer Mode is not enabled (DevToolsSecurity -status), so nothing checked the guest window's regions"
	echo "ppcguest OK except the skipped region check"
	exit 0
fi

echo "== region check (lldb): the guest window holds only our images, none is a host module"
"$HOST" --libsystem "$LIB" --alarm 40 "$G/neg" sleep 9000 > "$OUT/sleep.out" 2> "$OUT/sleep.err" < /dev/null &
CHILD=$!
for _ in $(seq 1 100); do grep -q "sleeping" "$OUT/sleep.out" && break; sleep 0.1; done
grep -q "sleeping" "$OUT/sleep.out" || fail "guest never printed"
W=$(sed -n 's/^ppcg_host: window \(0x[0-9a-f]*\)$/\1/p' "$OUT/sleep.err")
LO=$(sed -n 's/^ppcg_host: span libsystem \(0x[0-9a-f]*\) .*/\1/p' "$OUT/sleep.err")
[ -n "$W" ] && [ -n "$LO" ] || fail "no window or span report"
rm -f "$OUT/guest_lib.bin"
lldb --batch -p "$CHILD" -o "memory region --all" -o "image list" \
	-o "memory read --force --binary --outfile $OUT/guest_lib.bin --count 4096 $(printf '0x%x' $((W + LO)))" -o "detach" \
	2> "$OUT/lldb.err" > "$OUT/lldb.out" || true
kill "$CHILD" 2> /dev/null || true; wait "$CHILD" 2> /dev/null || true; CHILD=""
grep -E '^\[0x' "$OUT/lldb.out" > "$OUT/regions.txt" || true
[ -s "$OUT/regions.txt" ] || { cat "$OUT/lldb.err"; fail "no region listing (lldb attach failed?)"; }
python3 -I "$HERE/../regions.py" "$OUT/sleep.err" "$OUT/regions.txt" "$OUT/lldb.out" ppc
{ cat "$OUT/regions.txt"; printf '[0x%x-0x%x) rw-\n' $((W + 0x7f000000)) $((W + 0x7f004000)); } > "$OUT/regions_bad.txt"
if python3 -I "$HERE/../regions.py" "$OUT/sleep.err" "$OUT/regions_bad.txt" "$OUT/lldb.out" ppc > /dev/null 2>&1; then fail "regions.py accepted a foreign region in the window"; fi
# an independent second build of the dylib: comparing against the harness's own --libsystem file alone would be circular
as -o "$L/libsystem2.o" "$SRC/libsystem_ppc.s"
ld -dylib -install_name /usr/lib/libSystem.B.dylib -o "$L/libSystem2.dylib" "$L/libsystem2.o" "$L/libsystem_exit.o"
cmp -s -n 4096 "$OUT/guest_lib.bin" "$L/libSystem2.dylib" || fail "the guest's libSystem page differs from an independent build of our dylib"
echo "  ok: the first page of the guest's libSystem equals a second build of our dylib; a planted foreign region is rejected"
echo "  the differential run against the host libSystem is not possible: there is no ppc host here"
echo "ppcguest OK"
echo "mutation probes (slow, run separately): PPC_OUT=$PPC_OUT PPC_PREFIX=$PPC_PREFIX python3 -I tests/mldr/macos/ppcguest/probes.py"

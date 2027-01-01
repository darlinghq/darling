#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# x86_64 Mach-O guests on our private x86_64 libSystem through FEX on native arm64 (no Rosetta).
# Env: OUT, FEX_OUT, JOBS, RUN_X86_ROSETTA=1 (differential); probes.py redirects FEX_HOST_SRC, MLDR_DIR, LIBSYS_DIR.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/x86guest}"
FEX_OUT="${FEX_OUT:-$REPO/build-macos/fex}"
MLDR="${MLDR_DIR:-$HERE/../../../../src/startup/mldr/macos}"
LIBSYS_DIR="${LIBSYS_DIR:-$HERE/../../../../src/startup/mldr/macos/libsystem}"
. "$HERE/../../../../src/startup/mldr/macos/host/host_arch.sh"
require_host_arch arm64 "x86_64 guests run on FEX, arm64-host only"
mkdir -p "$OUT"
fail() { echo "FAIL: $*"; exit 4; }
CHILD=""; trap '[ -n "$CHILD" ] && kill "$CHILD" 2>/dev/null || true' EXIT

echo "===== x86_64 guest under FEX (arm64 host)"
env BUILD_ONLY=1 OUT="$FEX_OUT" HOST_OUT="$OUT/host" MLDR_DIR="$MLDR" JOBS="${JOBS:-4}" "$HERE/../../../../src/startup/mldr/emu/fex/macos/run.sh" > "$OUT/host.log" 2>&1 || { tail -30 "$OUT/host.log"; exit 1; }
cat > "$OUT/ent.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>com.apple.security.get-task-allow</key><true/></dict></plist>
PLIST
HOST="$OUT/host/fex_host"
codesign -s - -f --entitlements "$OUT/ent.plist" "$HOST" 2> /dev/null # lldb attaches for the region check

L="$OUT/lib"; rm -rf "$L"; mkdir -p "$L/tbd"
[ -z "${MUSL:-}" ] || export MUSL
"$LIBSYS_DIR/build.sh" "$LIBSYS_DIR" "$L" x86_64 > "$L/build.log" 2>&1 || { cat "$L/build.log"; exit 1; }
LIB="$L/libSystem.B.dylib"
cp "$LIBSYS_DIR/libSystem_x86_64.tbd" "$L/tbd/libSystem.tbd"
mkdir -p "$L/tbdb"; sed 's/symbols: *\[/symbols:         [ _dyld_stub_bindX,/' "$L/tbd/libSystem.tbd" > "$L/tbdb/libSystem.tbd" # neg calls the binder
sed 's#/usr/lib/libSystem.B.dylib#/usr/lib/libother.dylib#' "$L/tbd/libSystem.tbd" > "$L/tbd/libother.tbd"
CF=(-arch x86_64 -O1 -fno-stack-protector -ffreestanding -fno-builtin -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -Wl,-bind_at_load)
G="$OUT/g"; rm -rf "$G"; mkdir -p "$G"
for g in hello:"$HERE/../libsystem_hello.c" io:"$HERE/io.c" neg:"$HERE/neg.c" unalign:"$HERE/unalign.c" stale:"$HERE/../stale.c" winloop:"$HERE/../winloop.c" fixedwalk:"$HERE/../fixedwalk.c" commpage:"$HERE/../commpage_guest.c"; do
	clang "${CF[@]}" -Wl,-headerpad,0x1000 -L"$L/tbd$([ "${g%%:*}" = neg ] && echo b)" -lSystem "${g#*:}" -o "$G/${g%%:*}"
done
clang "${CF[@]}" -L"$L/tbd" -lother "$HERE/../libsystem_hello.c" -o "$G/hello_other"
clang "${CF[@]}" -DLIBSYS_PRIVATE -L"$L/tbd" -lSystem "$HERE/../libsystem_bsd.c" -o "$G/bsd"
clang -arch arm64 -O1 -fno-builtin -w -Wl,-e,_main "$HERE/../libsystem_bsd.c" -o "$G/bsd_ref"
python3 -I "$HERE/../libsystem_craft.py" "$G/hello" "$G/hello_dup"
# differential references: same sources against the host libSystem, entry is still main; they run only under Rosetta
clang -arch x86_64 -O1 -fno-builtin -Wl,-e,_main "$HERE/../libsystem_hello.c" -o "$G/hello_ref"
clang -arch x86_64 -O1 -fno-builtin -Wl,-e,_main "$HERE/io.c" -o "$G/io_ref"
# ld64 cannot import a name without an underscore from a .tbd: neg imports a same-length stand-in, renamed here
python3 -I -c 'import sys; p = sys.argv[1]; d = open(p, "rb").read(); assert d.count(b"_dyld_stub_bindX") >= 1; open(p, "wb").write(d.replace(b"_dyld_stub_bindX", b"dyld_stub_binder"))' "$G/neg"
codesign -s - -f "$G"/* 2> /dev/null
cp "$LIB" "$L/libother.dylib"; install_name_tool -id /usr/lib/libother.dylib "$L/libother.dylib" 2> /dev/null; codesign -s - -f "$L/libother.dylib" 2> /dev/null
printf 'file content\n' > "$OUT/in.txt"

echo "== link-time facts"
[ "$(lipo -archs "$LIB")" = x86_64 ] && [ "$(lipo -archs "$G/hello")" = x86_64 ] || fail "not x86_64 Mach-O"
[ "$(otool -L "$G/hello" | tail -n +2 | wc -l | tr -d ' ')" = 1 ] && otool -L "$G/hello" | grep -q '^	/usr/lib/libSystem.B.dylib ' || fail "hello must depend only on /usr/lib/libSystem.B.dylib"
[ "$(otool -L "$LIB" | tail -n +2 | wc -l | tr -d ' ')" = 1 ] || fail "private libSystem has dependencies" # only its own id
otool -D "$LIB" | tail -1 | grep -qx '/usr/lib/libSystem.B.dylib' || fail "install name"
GOT_EXP="$(nm -gU "$LIB" | awk '{print $3}' | grep -v dyld_stub_binder | LC_ALL=C sort | tr '\n' ' ')"
TBD_EXP="$(python3 -I "$LIBSYS_DIR/tbd_symbols.py" "$LIBSYS_DIR/libSystem_x86_64.tbd" | LC_ALL=C sort | tr '\n' ' ')"
[ "$GOT_EXP" = "$TBD_EXP" ] || fail "libSystem_x86_64.tbd does not list exactly the dylib's exports"
nm -gU "$LIB" | awk '{print $3}' | grep -qx dyld_stub_binder || fail "missing dyld_stub_binder export"
if nm -u "$LIB" | grep -q .; then fail "private libSystem has undefined symbols"; fi
NEXP="$(nm -gU "$LIB" | wc -l | tr -d ' ')"
echo "  ok: x86_64 slices; guest depends only on /usr/lib/libSystem.B.dylib; our dylib has that install name, $NEXP exports (incl. dyld_stub_binder), no imports"

# run NAME... : guest under the harness; stdin is in.txt, stdout to $OUT/o.out, stderr to $OUT/o.err, status in $rc
run() { rc=0; perl -e 'alarm 25; exec @ARGV' "$HOST" --libsystem "$LIB" "$@" > "$OUT/o.out" 2> "$OUT/o.err" < "$OUT/in.txt" || rc=$?; }

echo "== hello: through our dylib, native arm64, no Rosetta"
for args in "0" "0 7" "0 0" "0.5"; do
	# shellcheck disable=SC2086
	run "$G/hello" $args
	exp="$(echo "$args" | awk '{print ($2=="" ? 0 : $2)}')"
	[ "$rc" = "$exp" ] || fail "hello '$args': rc=$rc want $exp: $(tail -2 "$OUT/o.err")"
	[ "$(cat "$OUT/o.out")" = "hello from the guest" ] || fail "hello '$args': stdout '$(cat "$OUT/o.out")'"
done
grep -q '^fex_host: host arch=arm64 rosetta_translated=0$' "$OUT/o.err" || fail "not native arm64: $(head -1 "$OUT/o.err")"
ms=$(perl -MTime::HiRes=time -e '$t = time; system(@ARGV); open($o, ">&=3"); printf $o "%d", (time - $t) * 1000' \
	"$HOST" --libsystem "$LIB" "$G/hello" 0.5 3>&1 > /dev/null 2> /dev/null)
{ [ "$ms" -ge 400 ] && [ "$ms" -le 3000 ]; } || fail "sleep of 0.5 s took $ms ms (want 400 to 3000)"
echo "  ok: hello prints, exits 0 and 7, EBADF through carry and errno, nanosleep via select, arch=arm64 rosetta_translated=0"

echo "== io guest: open/read/write/lseek/close, mmap, rebased pointers, start vector"
rm -f "$OUT/out.txt"
run "$G/io" "$OUT/in.txt" "$OUT/out.txt"
[ "$rc" = 0 ] || fail "io rc=$rc: $(tail -2 "$OUT/o.err")"
[ "$(cat "$OUT/o.out")" = "$(printf 'table-0 table-1\nfile content\nio ok')" ] || fail "io stdout: $(cat "$OUT/o.out")"
[ "$(cat "$OUT/out.txt")" = "written by guest" ] && [ "$(stat -f %Lp "$OUT/out.txt")" = 600 ] || fail "io output file wrong"
echo "  ok: io guest exits 0, stdout and the file it wrote are exact"

echo "== unaligned guest accesses: movl/movq/movdqu, anonymous and shared file mappings, in a page and across 4K and 16K boundaries"
head -c 65536 /dev/zero > "$OUT/ua.bin"
run "$G/unalign" "$OUT/ua.bin"
{ [ "$rc" = 0 ] && grep -qx 'unalign: ok' "$OUT/o.err"; } || fail "unalign rc=$rc: $(tail -2 "$OUT/o.err")"
echo "  ok: the JIT's atomic stores and loads that fault on a misaligned address are emulated; the guest reads back every value"

echo "== translated code the guest replaces, rewrites or takes away: the new bytes must run, not the old translation"
for v in A B E G H I N; do # A: MAP_FIXED of a file, B: rewrite while RW then PROT_READ, E: the same on two pages, code in page 2, G: store into a RW page, H: read() into it, I: munmap and map again at the same address, N and V: map the page a compiled branch points at (mmap, vm_allocate)
	run "$G/stale" $v "$OUT/stale.bin"
	[ "$rc" = 12 ] || fail "stale $v: rc=$rc (11 means the old translation ran): $(tail -2 "$OUT/o.err")"
done
for v in C F; do # the page is gone (munmap, mprotect NONE): calling it must fault
	run "$G/stale" $v
	[ "$rc" = 70 ] || fail "stale $v: rc=$rc (11 means the old translation ran): $(tail -2 "$OUT/o.err")"
done
echo "  ok: stale A, B, E, G, H, I, N run the new code; C and F fault"

echo "== commpage: contents, the page above it, its read-only slot and the calls the slot refuses"
run "$G/commpage" read "$(sysctl -n hw.logicalcpu_max)"
{ [ "$rc" = 12 ] && [ "$(cat "$OUT/o.out")" = "commpage 64-bit" ]; } || fail "commpage read: rc=$rc stdout '$(cat "$OUT/o.out")': $(tail -2 "$OUT/o.err")"
for v in above:outside store:inside; do
	run "$G/commpage" "${v%:*}"
	{ [ "$rc" = 70 ] && grep -q "(${v#*:} the guest window)" "$OUT/o.err"; } || fail "commpage ${v%:*}: rc=$rc (want a fault ${v#*:} the window): $(tail -2 "$OUT/o.err")"
done
run "$G/commpage" near
{ [ "$rc" = 70 ] && grep -q "(outside the guest window)" "$OUT/o.err"; } || fail "commpage near: rc=$rc: $(tail -2 "$OUT/o.err")"
run "$G/commpage" past
[ "$rc" = 12 ] || fail "commpage past: rc=$rc: $(tail -2 "$OUT/o.err")"
run "$G/commpage" slot
[ "$rc" = 12 ] || fail "commpage slot: rc=$rc (the failed check's number): $(tail -2 "$OUT/o.err")"
run "$G/commpage" clock
[ "$rc" = 12 ] || fail "commpage clock: rc=$rc (the failed check's number): $(tail -2 "$OUT/o.err")"
echo "  ok: the guest reads the commpage and its clock; above it, a store and a base past the page fault; mmap, mprotect, munmap and vm_(de)allocate refuse the slot"

echo "== window allocator: freed ranges are reused, and a range the guest placed is never handed out"
run "$G/winloop"
[ "$rc" = 0 ] || fail "winloop: rc=$rc (97: a map failed, the round is on stderr): $(tail -2 "$OUT/o.err")"
run "$G/fixedwalk"
[ "$rc" = 0 ] || fail "fixedwalk: rc=$rc (92: a map failed, 93: a map returned the placed page): $(tail -2 "$OUT/o.err")"
echo "  ok: 40 x 1 GiB map and unmap; 70000 maps around a MAP_FIXED page"

echo "== BSD calls: libsystem_bsd.c on this libSystem vs the same source on the arm64 host libSystem (stdout, status)"
bsd_scratch() { rm -rf "$1"; mkdir -p "$1"; (cd "$1" && pwd -P); }
# distinctive stat fields: size 4 GiB + 10 (a sparse file; blocks differ), birth 2001 < mtime 2002 < atime 2003 < ctime now, user flag, mode 0640
printf 'fixture 10' > "$OUT/fx.txt"; truncate -s 4294967306 "$OUT/fx.txt"; chmod 0640 "$OUT/fx.txt"; touch -t 200101020304.05 "$OUT/fx.txt"; touch -m -t 200202030405.06 "$OUT/fx.txt"
touch -a -t 200303040506.07 "$OUT/fx.txt"; chflags hidden "$OUT/fx.txt"; chgrp "$(id -g)" "$OUT/fx.txt" # a non-zero gid
BIG=; [ "$(stat -f %i /usr/bin/true)" -gt 4294967295 ] && BIG=/usr/bin/true # a file whose inode needs all 64 bits, if this host has one
rr=0; (umask 022; perl -e 'alarm 25; exec @ARGV' "$G/bsd_ref" "$(bsd_scratch "$OUT/bsd_ref.dir")" "$OUT/fx.txt" /dev/null $BIG > "$OUT/bsd_ref.out" 2> /dev/null) || rr=$?
um="$(umask)"; umask 022; run "$G/bsd" "$(bsd_scratch "$OUT/bsd_gst.dir")" "$OUT/fx.txt" /dev/null $BIG; umask "$um"; cp "$OUT/o.out" "$OUT/bsd_gst.out"
[ "$rr" = 0 ] || fail "bsd reference rc=$rr: $(grep FAIL "$OUT/bsd_ref.out" | head -3 | tr '\n' ' ')"
[ "$rc" = 0 ] || fail "bsd guest rc=$rc: $(grep FAIL "$OUT/bsd_gst.out" | head -3 | tr '\n' ' ') $(tail -2 "$OUT/o.err")"
cmp -s "$OUT/bsd_ref.out" "$OUT/bsd_gst.out" || fail "bsd stdout differs: $(diff "$OUT/bsd_ref.out" "$OUT/bsd_gst.out" | head -4 | tr '\n' ' ')"
! grep -q FAIL "$OUT/bsd_gst.out" && [ "$(wc -l < "$OUT/bsd_gst.out")" -ge 170 ] && grep -q '^mode = 33156$' "$OUT/bsd_gst.out" || fail "bsd guest printed too few checks, or lost the variadic mode"
grep -q '^fx rdev = [1-9]' "$OUT/bsd_gst.out" && grep -q '^fx atime = 1046' "$OUT/bsd_gst.out" && grep -q '^fx gid = [1-9]' "$OUT/bsd_gst.out" && { [ -z "$BIG" ] || grep -q '^fx ino hi = [1-9]' "$OUT/bsd_gst.out"; } || fail "the stat fixture fields are not distinctive"
echo "  ok: $(wc -l < "$OUT/bsd_gst.out" | tr -d ' ') lines identical to the arm64 reference, rc 0 (variadic open mode, pipe in rdx, stat layout, errors included)"

echo "== differential: the same sources against the host libSystem"
if [ "${RUN_X86_ROSETTA:-}" = 1 ] && arch -x86_64 /usr/bin/true 2> /dev/null; then
	for args in "0" "0 7"; do
		# shellcheck disable=SC2086
		run "$G/hello" $args; ours="$rc $(cat "$OUT/o.out")"
		# shellcheck disable=SC2086
		rrc=0; arch -x86_64 "$G/hello_ref" $args > "$OUT/ref.out" 2> /dev/null || rrc=$?
		[ "$ours" = "$rrc $(cat "$OUT/ref.out")" ] || fail "differential hello '$args': ours '$ours' host '$rrc $(cat "$OUT/ref.out")'"
	done
	run "$G/io" "$OUT/in.txt" "$OUT/out.txt"; ours="$rc $(cat "$OUT/o.out") $(cat "$OUT/out.txt")"
	rrc=0; rm -f "$OUT/out.txt"; arch -x86_64 "$G/io_ref" "$OUT/in.txt" "$OUT/out.txt" > "$OUT/ref.out" 2> /dev/null || rrc=$?
	[ "$ours" = "$rrc $(cat "$OUT/ref.out") $(cat "$OUT/out.txt")" ] || fail "differential io: ours '$ours' host '$rrc $(cat "$OUT/ref.out")'"
	echo "  ok: stdout, exit status and written file equal the host-libSystem runs under Rosetta"
else
	echo "  SKIP: differential not run (needs RUN_X86_ROSETTA=1 and an installed Rosetta); references were built, nothing here requires Rosetta"
fi

echo "== negative controls: loud failure, harness status 70"
neg() { # name, expected stderr substring, harness args...
	local name="$1" want="$2"; shift 2
	rc=0; perl -e 'alarm 25; exec @ARGV' "$HOST" "$@" > "$OUT/o.out" 2> "$OUT/o.err" < /dev/null || rc=$?
	{ [ "$rc" = 70 ] && grep -qF -- "$want" "$OUT/o.err" && [ ! -s "$OUT/o.out" ]; } || fail "$name: rc=$rc stderr=$(tail -2 "$OUT/o.err")"
	echo "  ok: $name"
}
neg "binder told a dylib with another install name" "bind ordinal names a dylib that is not loaded" --libsystem "$L/libother.dylib" "$G/hello"
neg "wrong dylib path" "cannot open --libsystem" --libsystem "$L/nonexistent.dylib" "$G/hello"
neg "no --libsystem for a dependent guest" "no mapping for dependency /usr/lib/libSystem.B.dylib" "$G/hello"
neg "guest listing a dependency twice" "duplicate dependency /usr/lib/libSystem.B.dylib" --libsystem "$LIB" "$G/hello_dup"
neg "dependency without a table entry" "no mapping for dependency /usr/lib/libother.dylib" --libsystem "$LIB" "$G/hello_other"
neg "--alarm 0" "--alarm wants 1 to 3600 seconds" --alarm 0 "$G/hello"
neg "--alarm not a number" "--alarm wants 1 to 3600 seconds" --alarm x "$G/hello"
neg "i386 mode refuses an x86_64 guest" "not a Mach-O for this architecture" --mode i386 "$G/hello"
neg "--libsystem with a flat guest" "--libsystem is for Mach-O guests only" --libsystem "$LIB" "$OUT/in.txt"
nm_expect() { # mode, rc, stderr substring; stdout must stay empty; more arguments go to the guest
	local mode="$1" erc="$2" want="$3"
	shift 3
	run "$G/neg" "$mode" "$@"
	{ [ "$rc" = "$erc" ] && [ ! -s "$OUT/o.out" ] && grep -qF -- "$want" "$OUT/o.err"; } || fail "guest '$mode': rc=$rc (want $erc) stdout=$(wc -c < "$OUT/o.out") stderr=$(tail -2 "$OUT/o.err")"
	echo "  ok: guest '$mode' -> $erc"
}
nm_expect badsys 70 "unsupported guest syscall 0x2000fff"
nm_expect machclass 70 "unsupported guest syscall 0x100001a"
nm_expect linuxnum 70 "unsupported guest syscall 0x1 "
nm_expect select_fds 70 "unsupported guest select"
nm_expect binder 71 "dyld_stub_binder: lazy binding is not supported"
grep -qx "dyld_stub_binder: lazy binding is not supported" "$OUT/o.err" || fail "binder message lost its newline or a byte: $(tail -2 "$OUT/o.err")" # whole line, so a short write fails
nm_expect farptr 70 "guest address range 0x700000000000+0x4 is outside the guest window"
nm_expect hugeread 70 "outside the guest window"
nm_expect farstat 70 "outside the guest window"
nm_expect farpread 70 "outside the guest window"
nm_expect fartz 70 "outside the guest window"
nm_expect exit70 70 "guest exit status 70 is out of range or reserved"
nm_expect exit256 70 "guest exit status 256 is out of range or reserved"
nm_expect ret5 5 ""
nm_expect hole 14 "hole: EFAULT" # write from an unmapped 4K page that shares a populated host page: EFAULT, nothing written
nm_expect roread 14 "roread: EFAULT" # read into a read-only 4K page next to a writable one
for m in pnone_store pnone_load pnone_cross pnone_lock; do # a protection fault is not an alignment fault: no retry loop, the report and status 70
	rc=0; perl -e 'alarm 25; exec @ARGV' "$HOST" --libsystem "$LIB" --alarm 5 "$G/neg" "$m" > "$OUT/o.out" 2> "$OUT/o.err" < /dev/null || rc=$?
	{ [ "$rc" = 70 ] && grep -q '^fex_host: guest memory fault: signal' "$OUT/o.err"; } || fail "$m: rc=$rc $(tail -2 "$OUT/o.err")"
	echo "  ok: guest '$m' -> 70 with the fault report"
done
nm_expect wx 13 "wx: EACCES"
nm_expect badflags 22 "badflags: EINVAL"
nm_expect closestdio 9 "closestdio: EBADF"
nm_expect nullpath 0 "nullpath: EFAULT"
nm_expect zerolen 0 "zerolen: ok" # length 0 with an out-of-window pointer is a no-op; huge lengths exit 70 (the window check)
nm_expect mprot0 0 "mprot0: ok"
nm_expect fixed_ok 0 "fixed_ok: ok"
nm_expect fixed_refused 0 "fixed_refused: kept" "$OUT/in.txt"
nm_expect fixed_fail 0 "fixed_fail: EINVAL kept" "$OUT/in.txt"
nm_expect killother 1 "killother: EPERM"
nm_expect killposix 70 "unsupported guest kill without POSIX semantics"
nm_expect ioctl_unlisted 70 "unsupported guest ioctl 0x20007401"
nm_expect fcntl_unlisted 70 "unsupported guest fcntl command 8"
nm_expect gtod3 70 "unsupported guest gettimeofday with a third argument"
nm_expect dup2stdio 9 "dup2stdio: EBADF" "$OUT/in.txt"
nm_expect setflstdio 9 "setflstdio: EBADF"
ln -sf /dev/fd/1 "$OUT/devlink"
mkchain() { # prefix hops target: prefix1 -> prefix2 -> ... -> target
	local i
	for ((i = $2; i >= 1; i--)); do ln -sf "$([ "$i" = "$2" ] && echo "$3" || echo "$1$((i + 1))")" "$OUT/$1$i"; done
}
mkchain devc3_ 3 /dev/fd/1; mkchain devc9_ 9 /dev/fd/1; mkchain okc3_ 3 "$OUT/in.txt"; mkchain dang9_ 9 /dev/fd/77
mkdir -p "$OUT/rel/a/b"; up=$(printf '../%.0s' $(seq "$(cd "$OUT/rel" && pwd -P | tr -cd / | wc -c)")); ln -sf "${up}dev/fd/77" "$OUT/rel/dang" # fd 77 is not open: the link dangles, so only its relative target decides
nm_expect devfd 13 "devfd: EACCES" "$OUT/devlink" "$OUT/devc3_1" "$OUT/devc9_1" "$OUT/okc3_1" "$OUT/rel/dang" "$OUT/rel/a/b" "$OUT/dang9_1"
mkdir -p "$OUT/devdir/dev/fd"; printf x > "$OUT/devdir/dev/fd/f"
(cd /dev/fd && run "$G/neg" devcwd "$OUT/devdir/dev/fd"; echo "$rc" > "$OUT/devcwd.rc") # the harness itself starts inside /dev/fd
{ [ "$(cat "$OUT/devcwd.rc")" = 13 ] && grep -qF "devcwd: EACCES" "$OUT/o.err"; } || fail "guest 'devcwd': rc=$(cat "$OUT/devcwd.rc") stderr=$(tail -2 "$OUT/o.err")"
echo "  ok: guest 'devcwd' -> 13"
nm_expect pipefail 24 "pipefail: EMFILE"
nm_expect getcwdfit 0 "getcwdfit: ok"
nm_expect stdioflags 9 "stdioflags: EBADF"
nm_expect stathole 14 "stathole: EFAULT"
nm_expect preadro 14 "preadro: EFAULT"
nm_expect gtodhole 14 "gtodhole: EFAULT"
ln -sf in.txt "$OUT/link.txt"
nm_expect symlink 0 "symlink: ok" "$OUT/link.txt"
rc=0; perl -e 'alarm 25; exec @ARGV' "$HOST" --libsystem "$LIB" "$G/neg" openatfd3 > /dev/null 2> "$OUT/o.err" 3< "$OUT" || rc=$?
{ [ "$rc" = 9 ] && grep -q "openatfd3: EBADF" "$OUT/o.err"; } || fail "openat relative to an inherited host directory fd must be EBADF for the guest: rc=$rc"
echo "  ok: guest 'openatfd3' -> 9"
rc=0; perl -e 'alarm 25; exec @ARGV' "$HOST" --libsystem "$LIB" "$G/neg" fstatfd3 > /dev/null 2> "$OUT/o.err" 3< "$OUT/in.txt" || rc=$?
{ [ "$rc" = 9 ] && grep -q "fstatfd3: EBADF" "$OUT/o.err"; } || fail "fstat of an inherited host fd must be EBADF for the guest: rc=$rc"
echo "  ok: guest 'fstatfd3' -> 9"
rc=0; perl -e 'alarm 25; exec @ARGV' "$HOST" --libsystem "$LIB" "$G/neg" dup2host "$OUT/in.txt" > /dev/null 2> "$OUT/o.err" 3> "$OUT/fd3" || rc=$?
{ [ "$rc" = 9 ] && [ ! -s "$OUT/fd3" ] && grep -q "dup2host: EBADF" "$OUT/o.err"; } || fail "dup2 onto an inherited host fd must be EBADF for the guest: rc=$rc"
echo "  ok: guest 'dup2host' -> 9 (an inherited host fd is not a dup2 target)"
rc=0; perl -e 'alarm 25; exec @ARGV' "$HOST" --libsystem "$LIB" "$G/neg" fd3 > /dev/null 2> "$OUT/o.err" 3> "$OUT/fd3" || rc=$?
{ [ "$rc" = 9 ] && [ ! -s "$OUT/fd3" ] && grep -q "fd3: EBADF" "$OUT/o.err"; } || fail "fd 3 inherited from the host must be EBADF for the guest: rc=$rc size=$(wc -c < "$OUT/fd3")"
echo "  ok: guest 'fd3' -> 9 (host fd it did not open stays unreachable)"

echo "== region check (lldb): the guest window holds only our images, none is a host module"
"$HOST" --libsystem "$LIB" --alarm 40 "$G/hello" 9 > "$OUT/sleep.out" 2> "$OUT/sleep.err" < /dev/null &
CHILD=$!
for _ in $(seq 1 100); do grep -q "hello from the guest" "$OUT/sleep.out" && break; sleep 0.1; done
grep -q "hello from the guest" "$OUT/sleep.out" || fail "guest never printed"
W=$(sed -n 's/^fex_host: window \(0x[0-9a-f]*\)$/\1/p' "$OUT/sleep.err")
LO=$(sed -n 's/^fex_host: span libsystem \(0x[0-9a-f]*\) .*/\1/p' "$OUT/sleep.err")
[ -n "$W" ] && [ -n "$LO" ] || fail "no window or span report"
rm -f "$OUT/guest_lib.bin"
lldb --batch -p "$CHILD" -o "memory region --all" -o "image list" \
	-o "memory read --force --binary --outfile $OUT/guest_lib.bin --count 4096 $(printf '0x%x' $((W + LO)))" -o "detach" \
	2> "$OUT/lldb.err" > "$OUT/lldb.out" || true
kill "$CHILD" 2> /dev/null || true; wait "$CHILD" 2> /dev/null || true; CHILD=""
grep -E '^\[0x' "$OUT/lldb.out" > "$OUT/regions.txt" || true
[ -s "$OUT/regions.txt" ] || { cat "$OUT/lldb.err"; fail "no region listing (lldb attach failed?)"; }
python3 -I "$HERE/../regions.py" "$OUT/sleep.err" "$OUT/regions.txt" "$OUT/lldb.out"
# a foreign mapping inside the window must fail the same check (self-test of regions.py)
{ cat "$OUT/regions.txt"; printf '[0x%x-0x%x) rw-\n' $((W + 0x500000000)) $((W + 0x500004000)); } > "$OUT/regions_bad.txt"
if python3 -I "$HERE/../regions.py" "$OUT/sleep.err" "$OUT/regions_bad.txt" "$OUT/lldb.out" > /dev/null 2>&1; then fail "regions.py accepted a foreign region in the window"; fi
# compared with a second, independent build of the dylib: the check on the harness's own --libsystem file alone would be circular
"$LIBSYS_DIR/build.sh" "$LIBSYS_DIR" "$OUT/lib2" x86_64 > /dev/null 2>&1
cmp -s -n 4096 "$OUT/guest_lib.bin" "$OUT/lib2/libSystem.B.dylib" || fail "the guest's libSystem page differs from an independent build of our dylib"
echo "  ok: the first page of the guest's libSystem equals a second build of our dylib; a planted foreign region is rejected"
echo "x86guest OK"
echo "mutation probes (slow, run separately): FEX_OUT=$FEX_OUT python3 -I tests/mldr/macos/x86guest/probes.py"

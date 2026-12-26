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
[ "$(uname -m)" = "arm64" ] || { echo "FAIL: arm64 host expected"; exit 2; }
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
"$LIBSYS_DIR/build.sh" "$LIBSYS_DIR" "$L" x86_64 > "$L/build.log" 2>&1 || { cat "$L/build.log"; exit 1; }
LIB="$L/libSystem.B.dylib"
cp "$LIBSYS_DIR/libSystem_x86_64.tbd" "$L/tbd/libSystem.tbd"
mkdir -p "$L/tbdb"; sed 's/symbols: *\[/symbols:         [ _dyld_stub_bindX,/' "$L/tbd/libSystem.tbd" > "$L/tbdb/libSystem.tbd" # neg calls the binder
sed 's#/usr/lib/libSystem.B.dylib#/usr/lib/libother.dylib#' "$L/tbd/libSystem.tbd" > "$L/tbd/libother.tbd"
CF=(-arch x86_64 -O1 -fno-stack-protector -ffreestanding -fno-builtin -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -Wl,-bind_at_load)
G="$OUT/g"; rm -rf "$G"; mkdir -p "$G"
for g in hello:"$HERE/../libsystem_hello.c" io:"$HERE/io.c" neg:"$HERE/neg.c"; do
	clang "${CF[@]}" -Wl,-headerpad,0x1000 -L"$L/tbd$([ "${g%%:*}" = neg ] && echo b)" -lSystem "${g#*:}" -o "$G/${g%%:*}"
done
clang "${CF[@]}" -L"$L/tbd" -lother "$HERE/../libsystem_hello.c" -o "$G/hello_other"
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
want="___error __exit _close _exit _getpid _lseek _mmap _mprotect _munmap _nanosleep _open _read _write dyld_stub_binder "
[ "$(nm -gU "$LIB" | awk '{print $3}' | sort | tr '\n' ' ')" = "$want" ] || { nm -gU "$LIB"; fail "export set differs"; }
[ "$(nm -gU "$LIB" | awk '{print $3}' | grep -v dyld_stub_binder | sort | tr '\n' ' ')" = "$(grep 'symbols:' "$LIBSYS_DIR/libSystem_x86_64.tbd" | grep -o '[_A-Za-z0-9]*[A-Za-z0-9]' | grep -v '^symbols$' | sort | tr '\n' ' ')" ] || fail "libSystem_x86_64.tbd does not list exactly the dylib's exports"
if nm -u "$LIB" | grep -q .; then fail "private libSystem has undefined symbols"; fi
echo "  ok: x86_64 slices; guest depends only on /usr/lib/libSystem.B.dylib; our dylib has that install name, exactly 14 exports (13 functions plus dyld_stub_binder), no imports"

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
nm_expect exit70 70 "guest exit status 70 is out of range or reserved"
nm_expect exit256 70 "guest exit status 256 is out of range or reserved"
nm_expect ret5 5 ""
nm_expect hole 14 "hole: EFAULT" # write from an unmapped 4K page that shares a populated host page: EFAULT, nothing written
nm_expect roread 14 "roread: EFAULT" # read into a read-only 4K page next to a writable one
nm_expect wx 13 "wx: EACCES"
nm_expect badflags 22 "badflags: EINVAL"
nm_expect closestdio 9 "closestdio: EBADF"
nm_expect nullpath 0 "nullpath: EFAULT"
nm_expect zerolen 0 "zerolen: ok" # length 0 with an out-of-window pointer is a no-op; huge lengths exit 70 (the window check)
nm_expect mprot0 0 "mprot0: ok"
nm_expect fixed_ok 0 "fixed_ok: ok"
nm_expect fixed_refused 0 "fixed_refused: kept" "$OUT/in.txt"
nm_expect fixed_fail 0 "fixed_fail: EINVAL kept" "$OUT/in.txt"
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
python3 -I "$HERE/regions.py" "$OUT/sleep.err" "$OUT/regions.txt" "$OUT/lldb.out"
# a foreign mapping inside the window must fail the same check (self-test of regions.py)
{ cat "$OUT/regions.txt"; printf '[0x%x-0x%x) rw-\n' $((W + 0x500000000)) $((W + 0x500004000)); } > "$OUT/regions_bad.txt"
if python3 -I "$HERE/regions.py" "$OUT/sleep.err" "$OUT/regions_bad.txt" "$OUT/lldb.out" > /dev/null 2>&1; then fail "regions.py accepted a foreign region in the window"; fi
# compared with a second, independent build of the dylib: the check on the harness's own --libsystem file alone would be circular
"$LIBSYS_DIR/build.sh" "$LIBSYS_DIR" "$OUT/lib2" x86_64 > /dev/null 2>&1
cmp -s -n 4096 "$OUT/guest_lib.bin" "$OUT/lib2/libSystem.B.dylib" || fail "the guest's libSystem page differs from an independent build of our dylib"
echo "  ok: the first page of the guest's libSystem equals a second build of our dylib; a planted foreign region is rejected"
echo "x86guest OK"
echo "mutation probes (slow, run separately): FEX_OUT=$FEX_OUT python3 -I tests/mldr/macos/x86guest/probes.py"

#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# i386 Mach-O guests on our private i386 libSystem through FEX on native arm64 (no Rosetta).
# Env: OUT, FEX_OUT (an existing FEX build, see src/startup/mldr/emu/fex/macos/run.sh), JOBS, LD64 (the cctools-port ld64 that tests/mldr/macos/probes/toolchain/run.sh
# builds; default build-macos/toolchain/prefix/bin/powerpc-apple-darwin8-ld); probes.py redirects FEX_HOST_SRC, MLDR_DIR, LIBSYS_DIR.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/i386guest}"
FEX_OUT="${FEX_OUT:-$REPO/build-macos/fex}"
MLDR="${MLDR_DIR:-$HERE/../../../../src/startup/mldr/macos}"
LIBSYS_DIR="${LIBSYS_DIR:-$HERE/../../../../src/startup/mldr/macos/libsystem}"
MUSL="${MUSL:-$REPO/build-macos/musl}"
LD64="${LD64:-$REPO/build-macos/toolchain/prefix/bin/powerpc-apple-darwin8-ld}"
. "$HERE/../../../../src/startup/mldr/macos/host/host_arch.sh"
require_host_arch arm64 "i386 guests run on FEX, arm64-host only"
[ -x "$LD64" ] || { echo "FAIL: no cctools-port ld64 at $LD64 (run tests/mldr/macos/probes/toolchain/run.sh or set LD64)"; exit 2; }
export LD64 MUSL
mkdir -p "$OUT"
fail() { echo "FAIL: $*"; exit 4; }
CHILD=""; trap '[ -n "$CHILD" ] && kill "$CHILD" 2>/dev/null || true' EXIT

echo "===== i386 guest under FEX (arm64 host)"
env BUILD_ONLY=1 OUT="$FEX_OUT" HOST_OUT="$OUT/host" MLDR_DIR="$MLDR" JOBS="${JOBS:-4}" "$HERE/../../../../src/startup/mldr/emu/fex/macos/run.sh" > "$OUT/host.log" 2>&1 || { tail -30 "$OUT/host.log"; exit 1; }
cat > "$OUT/ent.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>com.apple.security.get-task-allow</key><true/></dict></plist>
PLIST
HOST="$OUT/host/fex_host"
codesign -s - -f --entitlements "$OUT/ent.plist" "$HOST" 2> /dev/null # lldb attaches for the region check

L="$OUT/lib"; rm -rf "$L"; mkdir -p "$L"
"$LIBSYS_DIR/build.sh" "$LIBSYS_DIR" "$L" i386 > "$L/build.log" 2>&1 || { cat "$L/build.log"; exit 1; }
LIB="$L/libSystem.B.dylib"
# a second dylib with another install name, for the binder's ordinal check
"$LD64" -arch i386 -dylib -macosx_version_min 10.6 -install_name /usr/lib/libother.dylib \
	-exported_symbols_list "$L/exports.txt" -o "$L/libother.dylib" \
	"$L/libsystem_i386.o" "$L/libsystem_malloc.o" "$L/libsystem_st.o" "$L/setjmp_i386.o" $(cat "$L/libc/gen/objs.txt")
G="$OUT/g"; rm -rf "$G"; mkdir -p "$G"
CC=(clang -target i386-apple-macos10.6 -O1 -ffreestanding -fno-builtin -fno-stack-protector)
# link NAME OBJECT DYLIB [ld flags]: min OS 10.6 gives compressed dyld info; -bind_at_load folds lazy binds into the main bind stream
link() { local name="$1" obj="$2" dylib="$3"; shift 3; "$LD64" -arch i386 -macosx_version_min 10.6 -e _main -bind_at_load -headerpad 0x1000 "$@" -o "$G/$name" "$obj" "$dylib"; }
"${CC[@]}" -fno-pic -c "$HERE/hello.c" -o "$G/hello.o"; link hello "$G/hello.o" "$LIB"
"${CC[@]}" -fPIC -c "$HERE/neg.c" -o "$G/neg.o"; link neg "$G/neg.o" "$LIB" -pie # PIE: its stubs are text-relocated
"${CC[@]}" -fno-pic -c "$HERE/io.c" -o "$G/io.o"; link io "$G/io.o" "$LIB"
"${CC[@]}" -fno-pic -c "$HERE/../stale.c" -o "$G/stale.o"; link stale "$G/stale.o" "$LIB"
for g in winloop fixedwalk machvm commpage_guest; do "${CC[@]}" -fno-pic -c "$HERE/../$g.c" -o "$G/$g.o"; link "$g" "$G/$g.o" "$LIB"; done
mv "$G/commpage_guest" "$G/commpage"
link winloop_hi "$G/winloop.o" "$LIB" -image_base 0x40000000 # the executable sits at the start of the mmap area
"${CC[@]}" -fPIC -c "$HERE/io.c" -o "$G/io_pie.o"; link io_pie "$G/io_pie.o" "$LIB" -pie
for g in ptrs bigaddend nodone; do "${CC[@]}" -fPIC -c "$HERE/$g.c" -o "$G/$g.o"; link "$g" "$G/$g.o" "$LIB" -pie; done
link hello_other "$G/hello.o" "$L/libother.dylib"
"${CC[@]}" -fno-pic -DNARROW -DNO_SCHED_YIELD -DLIBSYS_PRIVATE -c "$HERE/../libsystem_bsd.c" -o "$G/bsd.o"; link bsd "$G/bsd.o" "$LIB"
clang -arch arm64 -O1 -fno-builtin -w -DNARROW -DNO_SCHED_YIELD -Wl,-e,_main "$HERE/../libsystem_bsd.c" -o "$G/bsd_ref"; codesign -s - -f "$G/bsd_ref" 2> /dev/null
python3 -I "$HERE/../libsystem_craft.py" "$G/hello" "$G/hello_dup"
python3 -I "$HERE/craft.py" symbol "$G/hello" "$G/hello_sym"
python3 -I "$HERE/craft.py" ordinal "$G/hello" "$G/hello_ord"
python3 -I "$HERE/craft.py" rebase "$G/io_pie" "$G/io_big"
python3 -I "$HERE/craft.py" cutrebase=15 "$G/io_pie" "$G/io_cut15"
python3 -I "$HERE/craft.py" cutrebase=12 "$G/io_pie" "$G/io_cut12"
python3 -I "$HERE/craft.py" cutrebase=8 "$G/io_pie" "$G/io_cut8"
python3 -I "$HERE/craft.py" cutrebase=4 "$G/io_pie" "$G/io_cut4"
python3 -I "$HERE/craft.py" textend "$G/io_pie" "$G/io_textend"
python3 -I "$HERE/craft.py" cutbind "$G/hello" "$G/hello_cutbind"
python3 -I "$HERE/craft.py" unaligned "$G/hello" "$G/hello_unal"
python3 -I "$HERE/craft.py" nodone "$G/nodone" "$G/nodone.chk" # fails unless its bind stream ends without DONE: the guest that pins the binder's end rule for it
python3 -I "$HERE/craft.py" ops "$G/ptrs" "$G/ptrs.ops" # fails unless ld64 emitted the scaled-skip opcodes this guest exists for
python3 -I "$HERE/craft.py" strx "$LIB" "$L/lib_strx.dylib"
python3 -I "$HERE/craft.py" extdef "$LIB" "$L/lib_extdef.dylib"
printf 'file content\n' > "$OUT/in.txt"

echo "== link-time facts"
for f in "$LIB" "$G/hello" "$G/io_pie"; do file "$f" | grep -q 'Mach-O.* i386' || fail "$f is not an i386 Mach-O"; done
[ "$(otool -L "$G/hello" | tail -n +2 | wc -l | tr -d ' ')" = 1 ] && otool -L "$G/hello" | grep -q '^	/usr/lib/libSystem.B.dylib ' || fail "hello must depend only on /usr/lib/libSystem.B.dylib"
[ "$(otool -L "$LIB" | tail -n +2 | wc -l | tr -d ' ')" = 1 ] || fail "private libSystem has dependencies" # only its own id
otool -D "$LIB" | tail -1 | grep -qx '/usr/lib/libSystem.B.dylib' || fail "install name"
for f in "$LIB" "$G/hello" "$G/io_pie"; do
	otool -l "$f" | grep -q LC_DYLD_INFO_ONLY || fail "$f: min OS 10.6 should give compressed dyld info"
	! otool -l "$f" | grep -q '__IMPORT' || fail "$f: __IMPORT segment (writable stubs) is not supported"
done
otool -hv "$G/io_pie" | grep -q ' PIE' && ! otool -hv "$G/hello" | grep -q ' PIE' || fail "io_pie must be PIE and hello fixed-address"
GOT_EXPORTS="$(nm -gU "$LIB" | awk '{print $3}' | grep -v dyld_stub_binder | LC_ALL=C sort | tr '\n' ' ')"
TBD_EXPORTS="$(sed -n '/symbols:/,/\]/p' "$LIBSYS_DIR/libSystem_i386.tbd" | tr -d ' \n' | sed 's/symbols:\[//; s/\]//' | tr ',' '\n' | LC_ALL=C sort | tr '\n' ' ')"
nm -gU "$LIB" | awk '{print $3}' | grep -qx 'dyld_stub_binder' || fail "dyld_stub_binder missing"
! nm -gU "$LIB" | awk '{print $3}' | grep -qx '_sched_yield' || fail "_sched_yield must not be exported on i386"
[ "$GOT_EXPORTS" = "$TBD_EXPORTS" ] || { nm -gU "$LIB"; fail "libSystem_i386.tbd does not list exactly the dylib's exports"; }
if nm -u "$LIB" | grep -q .; then nm -u "$LIB"; fail "private libSystem has undefined symbols"; fi
NEXP="$(nm -gU "$LIB" | wc -l | tr -d ' ')"
echo "  ok: i386 slices; guest depends only on /usr/lib/libSystem.B.dylib; our dylib has that install name, $NEXP exports (tbd + dyld_stub_binder, no sched_yield), no imports; compressed dyld info, no __IMPORT"

# run NAME... : guest under the harness; stdin is in.txt, stdout to $OUT/o.out, stderr to $OUT/o.err, status in $rc
run() { rc=0; perl -e 'alarm 25; exec @ARGV' "$HOST" --mode i386 --libsystem "$LIB" "$@" > "$OUT/o.out" 2> "$OUT/o.err" < "$OUT/in.txt" || rc=$?; }

echo "== hello: through our dylib, native arm64, no Rosetta"
for args in "0" "0 7" "0 0" "0.5"; do
	read -r -a av <<< "$args"
	run "$G/hello" "${av[@]}"
	exp="$(echo "$args" | awk '{print ($2=="" ? 0 : $2)}')"
	[ "$rc" = "$exp" ] || fail "hello '$args': rc=$rc want $exp: $(tail -2 "$OUT/o.err")"
	[ "$(cat "$OUT/o.out")" = "hello from the guest" ] || fail "hello '$args': stdout '$(cat "$OUT/o.out")'"
done
grep -q '^fex_host: host arch=arm64 rosetta_translated=0$' "$OUT/o.err" || fail "not native arm64: $(head -1 "$OUT/o.err")"
ms=$(perl -MTime::HiRes=time -e '$t = time; system(@ARGV); open($o, ">&=3"); printf $o "%d", (time - $t) * 1000' \
	"$HOST" --mode i386 --libsystem "$LIB" "$G/hello" 0.5 3>&1 > /dev/null 2> /dev/null)
{ [ "$ms" -ge 400 ] && [ "$ms" -le 3000 ]; } || fail "sleep of 0.5 s took $ms ms (want 400 to 3000)"
echo "  ok: hello prints, exits 0 and 7, EBADF through carry and errno, nanosleep via select, arch=arm64 rosetta_translated=0"

echo "== io guest: open/read/write/lseek (64-bit off_t)/close, mmap, start vector; fixed-address and PIE"
for g in io io_pie; do
	rm -f "$OUT/out.txt"
	run "$G/$g" "$OUT/in.txt" "$OUT/out.txt"
	[ "$rc" = 0 ] || fail "$g rc=$rc: $(tail -2 "$OUT/o.err")"
	[ "$(cat "$OUT/o.out")" = "$(printf 'table-0 table-1\nfile content\nio ok')" ] || fail "$g stdout: $(cat "$OUT/o.out")"
	[ "$(cat "$OUT/out.txt")" = "written by guest" ] && [ "$(stat -f %Lp "$OUT/out.txt")" = 600 ] || fail "$g output file wrong"
done
grep -q '^fex_host: span exe 0x0000000080000000 ' "$OUT/o.err" || fail "io_pie was not slid to 2 GiB: $(grep span "$OUT/o.err")"
echo "  ok: both io guests exit 0, stdout and the file they wrote are exact; the PIE one was slid and its text and data rebased"

echo "== nodone guest: a bind stream of 4k bytes that ends without DONE"
run "$G/nodone"
{ [ "$rc" = 0 ] && [ "$(cat "$OUT/o.out")" = "nodone ok" ]; } || fail "nodone rc=$rc stdout '$(cat "$OUT/o.out")': $(tail -2 "$OUT/o.err")"
echo "  ok: the bind stream's end counts as DONE after an action opcode (i386)"

echo "== ptrs guest: scaled-skip rebase and bind opcodes with 4-byte pointers"
run "$G/ptrs"
{ [ "$rc" = 0 ] && [ "$(cat "$OUT/o.out")" = "ptrs ok" ]; } || fail "ptrs rc=$rc stdout '$(cat "$OUT/o.out")': $(tail -2 "$OUT/o.err")"
echo "  ok: pointers after 0x40-class and 0xb0-class opcodes are right"

echo "== translated code the guest replaces, rewrites or takes away: the new bytes must run, not the old translation"
for v in A B E G H I N V; do # A: MAP_FIXED of a file, B: rewrite while RW then PROT_READ, E: the same on two pages, code in page 2, G: store into a RW page, H: read() into it, I: munmap and map again at the same address, N and V: map the page a compiled branch points at (mmap, vm_allocate)
	run "$G/stale" $v "$OUT/stale.bin"
	[ "$rc" = 12 ] || fail "stale $v: rc=$rc (11 means the old translation ran): $(tail -2 "$OUT/o.err")"
done
for v in C D F; do # the page is gone (munmap, vm_deallocate, mprotect NONE): calling it must fault
	run "$G/stale" $v
	[ "$rc" = 70 ] || fail "stale $v: rc=$rc (11 means the old translation ran): $(tail -2 "$OUT/o.err")"
done
echo "  ok: stale A, B, E, G, H, I, N, V run the new code; C and D and F fault"

echo "== commpage: contents, the page above it, its read-only slot and the calls the slot refuses"
run "$G/commpage" read "$(sysctl -n hw.logicalcpu_max)"
{ [ "$rc" = 12 ] && [ "$(cat "$OUT/o.out")" = "commpage 32-bit" ]; } || fail "commpage read: rc=$rc stdout '$(cat "$OUT/o.out")': $(tail -2 "$OUT/o.err")"
for v in above:inside store:inside; do
	run "$G/commpage" "${v%:*}"
	{ [ "$rc" = 70 ] && grep -q "(${v#*:} the guest window)" "$OUT/o.err"; } || fail "commpage ${v%:*}: rc=$rc (want a fault ${v#*:} the window): $(tail -2 "$OUT/o.err")"
done
run "$G/commpage" slot
[ "$rc" = 12 ] || fail "commpage slot: rc=$rc (the failed check's number): $(tail -2 "$OUT/o.err")"
run "$G/commpage" clock
[ "$rc" = 12 ] || fail "commpage clock: rc=$rc (the failed check's number): $(tail -2 "$OUT/o.err")"
echo "  ok: the guest reads the commpage and its clock; above it and a store fault; mmap, mprotect, munmap and vm_(de)allocate refuse the slot"

echo "== window allocator: freed ranges are reused, and a range the guest placed is never handed out"
run "$G/winloop"
[ "$rc" = 0 ] || fail "winloop: rc=$rc (97: a map failed, the round is on stderr): $(tail -2 "$OUT/o.err")"
run "$G/winloop_hi"
[ "$rc" = 0 ] || fail "winloop_hi (image at 0x40000000, inside the mmap area): rc=$rc: $(tail -2 "$OUT/o.err")"
run "$G/fixedwalk"
[ "$rc" = 0 ] || fail "fixedwalk: rc=$rc (92: a map failed, 93: a map returned the placed page): $(tail -2 "$OUT/o.err")"
run "$G/machvm"
[ "$rc" = 0 ] || fail "machvm: rc=$rc (10 + step; 13: mmap overlapped vm_allocate, 15: freed range not reused, 19: a fixed vm_allocate page was handed out): $(tail -2 "$OUT/o.err")"
echo "  ok: 1400 x 1 MiB map and unmap in a 1 GiB area; 70000 maps around a MAP_FIXED page; vm_allocate and mmap share the area"

echo "== BSD calls: libsystem_bsd.c (-DNARROW) on this libSystem vs the same source on the arm64 host libSystem (stdout, status)"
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
echo "  ok: $(wc -l < "$OUT/bsd_gst.out" | tr -d ' ') lines identical to the arm64 reference, rc 0 (stack-passed arguments, 64-bit off_t pairs, pipe in edx, every field of the 108-byte stat)"

echo "== differential: no host reference exists for i386"
echo "  SKIP: this host's libSystem has no i386 slice and Rosetta runs x86_64 only: the arm64 build of the same source above is the reference"

echo "== negative controls: loud failure, harness status 70"
neg() { # name, expected stderr substring, harness args...
	local name="$1" want="$2"; shift 2
	rc=0; perl -e 'alarm 25; exec @ARGV' "$HOST" "$@" > "$OUT/o.out" 2> "$OUT/o.err" < /dev/null || rc=$?
	{ [ "$rc" = 70 ] && grep -qF -- "$want" "$OUT/o.err" && [ ! -s "$OUT/o.out" ]; } || fail "$name: rc=$rc stderr=$(tail -2 "$OUT/o.err")"
	echo "  ok: $name"
}
I="--mode i386"
# shellcheck disable=SC2086
{
neg "binder told a dylib with another install name" "bind ordinal names a dylib that is not loaded" $I --libsystem "$L/libother.dylib" "$G/hello"
neg "bind ordinal past the dependencies" "bind dylib ordinal out of range" $I --libsystem "$LIB" "$G/hello_ord"
neg "bound symbol the dylib does not export" "bind symbol not found" $I --libsystem "$LIB" "$G/hello_sym"
neg "dylib name offset past its string table" "bind dylib symbol name outside string table" $I --libsystem "$L/lib_strx.dylib" "$G/hello"
neg "dylib external symbol range past its table" "bind dylib symbol table bad extdef range" $I --libsystem "$L/lib_extdef.dylib" "$G/hello"
neg "rebased pointer that no longer fits 32 bits" "rebase rebased pointer does not fit 32 bits" $I --libsystem "$LIB" "$G/io_big"
neg "rebase stream cut at an opcode boundary, length not a multiple of 4" "rebase opcode stream ends without DONE" $I --libsystem "$LIB" "$G/io_cut15"
neg "rebase stream cut inside an operand" "rebase opcode stream truncated in uleb128" $I --libsystem "$LIB" "$G/io_cut12"
# accepted by design (PROVENANCE): a cut at a 4k opcode boundary is ld64's own shape; the guest, not the binder, then fails
for g in io_cut8 io_cut4; do
	run "$G/$g" "$OUT/in.txt" "$OUT/out.txt"
	{ [ "$rc" = 70 ] && ! grep -q '^launcher:' "$OUT/o.err" && grep -q 'guest memory fault\|guest exception' "$OUT/o.err"; } || fail "$g: rc=$rc stderr=$(tail -2 "$OUT/o.err")"
done
echo "  ok: rebase stream cut at 8 or 4 bytes: accepted by the binder, the guest dies on its own (exit 70, no launcher message)"
neg "bind stream cut before its DONE" "bind opcode stream ends without DONE" $I --libsystem "$LIB" "$G/hello_cutbind"
neg "bind slot not 4-byte aligned" "bind target not 4-byte aligned" $I --libsystem "$LIB" "$G/hello_unal"
neg "text slot crossing the end of its segment" "rebase target outside segment" $I --libsystem "$LIB" "$G/io_textend"
neg "bound address plus addend above 32 bits" "bind bound address does not fit 32 bits" $I --libsystem "$LIB" "$G/bigaddend"
neg "wrong dylib path" "cannot open --libsystem" $I --libsystem "$L/nonexistent.dylib" "$G/hello"
neg "no --libsystem for a dependent guest" "no mapping for dependency /usr/lib/libSystem.B.dylib" $I "$G/hello"
neg "guest listing a dependency twice" "duplicate dependency /usr/lib/libSystem.B.dylib" $I --libsystem "$LIB" "$G/hello_dup"
neg "dependency without a table entry" "no mapping for dependency /usr/lib/libother.dylib" $I --libsystem "$LIB" "$G/hello_other"
neg "x86_64 mode refuses an i386 guest" "not a Mach-O for this architecture" --libsystem "$LIB" "$G/hello"
neg "--libsystem with a flat guest" "--libsystem is for Mach-O guests only" $I --libsystem "$LIB" "$OUT/in.txt"
}
nm_expect() { # mode, rc, stderr substring; stdout must stay empty; more arguments go to the guest
	local mode="$1" erc="$2" want="$3"
	shift 3
	run "$G/neg" "$mode" "$@"
	{ [ "$rc" = "$erc" ] && [ ! -s "$OUT/o.out" ] && grep -qF -- "$want" "$OUT/o.err"; } || fail "guest '$mode': rc=$rc (want $erc) stdout=$(wc -c < "$OUT/o.out") stderr=$(tail -2 "$OUT/o.err")"
	echo "  ok: guest '$mode' -> $erc"
}
nm_expect badsys 70 "unsupported guest syscall 0xfff at eip 0x"
nm_expect machtrap 70 "unsupported guest syscall 0xffffffe6 "
nm_expect x64num 70 "unsupported guest syscall 0x2000004 "
nm_expect select_fds 70 "unsupported guest select"
nm_expect farptr 70 "guest address range 0xfffffffc+0x8 is outside the guest window"
nm_expect hugeread 70 "guest address range 0x1000+0xffffffff is outside the guest window"
nm_expect farstat 70 "outside the guest window"
nm_expect farpread 70 "outside the guest window"
nm_expect fartz 70 "outside the guest window"
nm_expect exit70 70 "guest exit status 70 is out of range or reserved"
nm_expect exit256 70 "guest exit status 256 is out of range or reserved"
nm_expect ret5 5 ""
nm_expect int81 70 "unsupported guest mach trap 0 "
nm_expect int82 70 "guest exception: trap 13"
nm_expect stackhole 0 "stackhole: EFAULT"
nm_expect textro 14 "textro: EFAULT"
nm_expect hole 14 "hole: EFAULT"
nm_expect roread 14 "roread: EFAULT"
nm_expect wx 13 "wx: EACCES"
nm_expect badflags 22 "badflags: EINVAL"
nm_expect closestdio 9 "closestdio: EBADF"
nm_expect nullpath 0 "nullpath: EFAULT"
nm_expect zerolen 0 "zerolen: ok"
nm_expect mprot0 0 "mprot0: ok"
nm_expect fixed_ok 0 "fixed_ok: ok"
nm_expect fixed_fail 0 "fixed_fail: EINVAL kept" "$OUT/in.txt"
nm_expect killother 1 "killother: EPERM"
nm_expect killposix 70 "unsupported guest kill without POSIX semantics"
nm_expect ioctl_unlisted 70 "unsupported guest ioctl 0x20007401"
nm_expect fcntl_unlisted 70 "unsupported guest fcntl command 8"
nm_expect gtod3 70 "unsupported guest gettimeofday with a third argument"
nm_expect dup2stdio 9 "dup2stdio: EBADF" "$OUT/in.txt"
nm_expect setflstdio 9 "setflstdio: EBADF"
ln -sf /dev/fd/1 "$OUT/devlink"
mkdir -p "$OUT/rel/a/b"; up=$(printf '../%.0s' $(seq "$(cd "$OUT/rel" && pwd -P | tr -cd / | wc -c)")); ln -sf "${up}dev/fd/77" "$OUT/rel/dang" # fd 77 is not open: the link dangles, so only its relative target decides
nm_expect devfd 13 "devfd: EACCES" "$OUT/devlink" "$OUT/rel/dang" "$OUT/rel/a/b"
nm_expect pipefail 24 "pipefail: EMFILE"
nm_expect getcwdfit 0 "getcwdfit: ok"
nm_expect stdioflags 9 "stdioflags: EBADF"
nm_expect stathole 14 "stathole: EFAULT"
nm_expect statsize 0 "statsize: ok"
nm_expect preadro 14 "preadro: EFAULT"
nm_expect pread_hi 0 "pread_hi: ok" "$OUT/in.txt"
nm_expect gtodhole 14 "gtodhole: EFAULT"
ln -sf in.txt "$OUT/link.txt"
nm_expect symlink 0 "symlink: ok" "$OUT/link.txt"
rc=0; perl -e 'alarm 25; exec @ARGV' "$HOST" --mode i386 --libsystem "$LIB" "$G/neg" openatfd3 > /dev/null 2> "$OUT/o.err" 3< "$OUT" || rc=$?
{ [ "$rc" = 9 ] && grep -q "openatfd3: EBADF" "$OUT/o.err"; } || fail "openat relative to an inherited host directory fd must be EBADF for the guest: rc=$rc"
echo "  ok: guest 'openatfd3' -> 9"
rc=0; perl -e 'alarm 25; exec @ARGV' "$HOST" --mode i386 --libsystem "$LIB" "$G/neg" fstatfd3 > /dev/null 2> "$OUT/o.err" 3< "$OUT/in.txt" || rc=$?
{ [ "$rc" = 9 ] && grep -q "fstatfd3: EBADF" "$OUT/o.err"; } || fail "fstat of an inherited host fd must be EBADF for the guest: rc=$rc"
echo "  ok: guest 'fstatfd3' -> 9"
rc=0; perl -e 'alarm 25; exec @ARGV' "$HOST" --mode i386 --libsystem "$LIB" "$G/neg" dup2host "$OUT/in.txt" > /dev/null 2> "$OUT/o.err" 3> "$OUT/fd3" || rc=$?
{ [ "$rc" = 9 ] && [ ! -s "$OUT/fd3" ] && grep -q "dup2host: EBADF" "$OUT/o.err"; } || fail "dup2 onto an inherited host fd must be EBADF for the guest: rc=$rc"
echo "  ok: guest 'dup2host' -> 9 (an inherited host fd is not a dup2 target)"
rc=0; perl -e 'alarm 25; exec @ARGV' "$HOST" --mode i386 --libsystem "$LIB" "$G/neg" fd3 > /dev/null 2> "$OUT/o.err" 3> "$OUT/fd3" || rc=$?
{ [ "$rc" = 9 ] && [ ! -s "$OUT/fd3" ] && grep -q "fd3: EBADF" "$OUT/o.err"; } || fail "fd 3 inherited from the host must be EBADF for the guest: rc=$rc size=$(wc -c < "$OUT/fd3")"
echo "  ok: guest 'fd3' -> 9 (host fd it did not open stays unreachable)"

echo "== region check (lldb): the guest window holds only our images, none is a host module"
"$HOST" --mode i386 --libsystem "$LIB" --alarm 40 "$G/hello" 9 > "$OUT/sleep.out" 2> "$OUT/sleep.err" < /dev/null &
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
python3 -I "$HERE/../regions.py" "$OUT/sleep.err" "$OUT/regions.txt" "$OUT/lldb.out" i386
# a foreign mapping inside the window must fail the same check (self-test of regions.py)
{ cat "$OUT/regions.txt"; printf '[0x%x-0x%x) rw-\n' $((W + 0x20000000)) $((W + 0x20004000)); } > "$OUT/regions_bad.txt"
if python3 -I "$HERE/../regions.py" "$OUT/sleep.err" "$OUT/regions_bad.txt" "$OUT/lldb.out" i386 > /dev/null 2>&1; then fail "regions.py accepted a foreign region in the window"; fi
# compared with a second, independent build of the dylib: the check on the harness's own --libsystem file alone would be circular
"$LIBSYS_DIR/build.sh" "$LIBSYS_DIR" "$OUT/lib2" i386 > /dev/null 2>&1
cmp -s -n 4096 "$OUT/guest_lib.bin" "$OUT/lib2/libSystem.B.dylib" || fail "the guest's libSystem page differs from an independent build of our dylib"
echo "  ok: the first page of the guest's libSystem equals a second build of our dylib; a planted foreign region is rejected"
echo "i386guest OK"
echo "mutation probes (slow, run separately): FEX_OUT=$FEX_OUT LD64=$LD64 python3 -I tests/mldr/macos/i386guest/probes.py"

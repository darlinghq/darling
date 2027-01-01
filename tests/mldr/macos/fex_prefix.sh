#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Negative tests for fex_host: illegal instructions, and the syscall instructions behind every legacy and REX prefix.
# A CPU ignores 66/67/F2/F3/segment/REX prefixes on SYSCALL, SYSENTER and INT and raises #UD for F0. fex_host
# runs a prefixed SYSCALL under the same policy as the plain one, and refuses every other prefixed form.
# Env: FEX_OUT, OUT, HOST_OUT.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
FEX_DIR="$REPO/src/startup/mldr/emu/fex/macos"
MLDR="$REPO/src/startup/mldr/macos"
FEX_OUT="${FEX_OUT:-$REPO/build-macos/fex}"
OUT="${OUT:-$REPO/build-macos/tests}"
SB="$OUT/fex_prefix"
HOST_OUT="${HOST_OUT:-$SB/host}"
mkdir -p "$SB/guests" "$HOST_OUT"
fail() { echo "FAIL: $*"; exit 4; }

BUILD_ONLY=1 OUT="$FEX_OUT" HOST_OUT="$HOST_OUT" "$FEX_DIR/run.sh"
B="$FEX_OUT/build"
HOST="$HOST_OUT/fex_host"
FLAGS="$(ninja -C "$B" -t commands FEXCore | grep 'Interface/Core/Core.cpp$' | sed -e 's|^[^ ]* ||' -e 's| -MD .*||' || true)"
[ -n "$FLAGS" ] || fail "cannot read FEXCore compile flags from $B"
LIBS="$(find "$B" -name '*.a' ! -name 'libJemallocLibs.a' | sort | tr '\n' ' ')"

# Guests write "ran\n" through the instruction under test, then exit 7 through the plain one.
python3 -I - "$FEX_DIR/mkguest.py" "$SB/guests" <<'PY'
import pathlib, struct, sys

ns = {}
exec(pathlib.Path(sys.argv[1]).read_text().rsplit("\nmain()", 1)[0], ns)
out = pathlib.Path(sys.argv[2])
msg = b"ran\n"
prefixes = {"none": b"", "osize": b"\x66", "asize": b"\x67", "repne": b"\xF2", "rep": b"\xF3", "cs": b"\x2E",
            "ss": b"\x36", "ds": b"\x3E", "es": b"\x26", "fs": b"\x64", "gs": b"\x65", "osize2": b"\x66\x66", "lock": b"\xF0"}
rex = {"rex": b"\x40", "rexw": b"\x48", "rexwrxb": b"\x4F"}
forms = {"int80": b"\xCD\x80", "int81": b"\xCD\x81", "sysenter": b"\x0F\x34"}

push, mov_eax = ns["push32"], ns["mov_eax"]
exit7 = push(7) + b"\x50" + mov_eax(1) + b"\xCD\x80"
for pn, p in prefixes.items():
    for fn, f in forms.items():
        setup = push(len(msg)) + push(0x1400) + push(1) + b"\x50" + mov_eax(4)
        trap = p + f
        if fn == "sysenter":  # call/pop edx = return address, ecx = esp
            trap = b"\xE8\x02\x00\x00\x00\xEB" + bytes([5 + len(trap)]) + b"\x5A\x89\xE1" + trap + b"\x0F\x0B"
        ns["i386_code"] = lambda mode, m, c=setup + trap + exit7: c
        image = bytearray(ns["build_macho"]("i386", "hello"))
        image[0x400:0x400 + 16] = msg.ljust(16, b"\0")
        (out / f"i_{fn}_{pn}.bin").write_bytes(image)

def flat(code):
    img = bytearray(0x200)
    img[:len(code)] = code
    img[0x100:0x100 + len(msg)] = msg
    return img

write = mov_eax(0x2000004) + ns["mov_edi"](1) + ns["mov_esi"](0x10100) + ns["mov_edx"](len(msg))
exit7 = mov_eax(0x2000001) + ns["mov_edi"](7) + b"\x0F\x05"
for pn, p in {**prefixes, **rex}.items():
    for fn, f in {"syscall": b"\x0F\x05", **forms}.items():
        (out / f"x_{fn}_{pn}.bin").write_bytes(flat(write + p + f + exit7))
# The same prefixes on a SYSCALL that fails, write to fd 99: exit 4 unless errno is EBADF where execution resumes
# (the nops are eaten by a resume inside the instruction), 3 unless carry was set, else the write and exit 7.
def exit_with(n):
    return mov_eax(0x2000001) + ns["mov_edi"](n) + b"\x0F\x05"
bad = mov_eax(0x2000004) + ns["mov_edi"](99) + ns["mov_esi"](0x10100) + ns["mov_edx"](len(msg))
good = write + b"\x0F\x05" + exit7
for pn, p in {**prefixes, **rex}.items():
    if pn != "lock":
        check = b"\x90" * 4 + b"\x0F\x92\xC3" + b"\x83\xF8\x09"  # setc bl; cmp eax, 9
        check += b"\x75" + bytes([4 + len(good) + len(exit_with(3))])  # jne to exit 4
        check += b"\x84\xDB\x74" + bytes([len(good)])  # test bl, bl; je to exit 3
        (out / f"x_fail_{pn}.bin").write_bytes(flat(bad + p + b"\x0F\x05" + check + good + exit_with(3) + exit_with(4)))
# UD2, UD1, UD0 and a locked register operand, in both modes
for name, code in (("ud2", b"\x0F\x0B"), ("ud1", b"\x0F\xB9\xC0"), ("ud0", b"\x0F\xFF\xC0"), ("lockreg", b"\xF0\x01\xC0")):
    (out / f"x_ill_{name}.bin").write_bytes(flat(code + write + b"\x0F\x05" + exit7))
    ns["i386_code"] = lambda mode, m, c=code + push(len(msg)) + push(0x1400) + push(1) + b"\x50" + mov_eax(4) + b"\xCD\x80": c
    (out / f"i_ill_{name}.bin").write_bytes(ns["build_macho"]("i386", "hello"))
PY

run_guest() { # BIN MODE GUEST; prints the exit status, output in $SB/run.out and .err
	local rc=0
	perl -e 'alarm 20; exec @ARGV' "$1" --mode "$2" --alarm 5 "$3" >"$SB/run.out" 2>"$SB/run.err" || rc=$?
	echo "$rc"
}
ran() { printf 'ran\n' | cmp -s - "$SB/run.out"; }
# refused: a harness failure that names the instruction, and nothing was written
refused() { [ "$1" = 70 ] && [ ! -s "$SB/run.out" ] && grep -qE '^fex_host: (unexpected 32-bit syscall opcode|guest exception: trap|FEXCore: Invalid instruction)' "$SB/run.err"; }

n=0
for g in "$SB"/guests/*.bin; do
	name="$(basename "$g" .bin)"
	case "$name" in i_*) mode=i386 ;; *) mode=x86_64 ;; esac
	rc="$(run_guest "$HOST" "$mode" "$g")"
	case "$name" in
		i_int80_none | i_sysenter_none | x_syscall_lock) want=refused; [ "$name" = x_syscall_lock ] || want=runs ;;
		x_syscall_* | x_fail_*) want=runs ;;
		i_int81_none) want=trap ;;
		*) want=refused ;;
	esac
	case "$want" in
		runs) { [ "$rc" = 7 ] && ran; } || fail "$name: rc=$rc, want the write and exit 7: $(tail -3 "$SB/run.err")" ;;
		trap) { [ "$rc" = 70 ] && [ ! -s "$SB/run.out" ] && grep -q '^fex_host: unsupported guest mach trap 4 ' "$SB/run.err"; } || fail "$name: rc=$rc: $(tail -3 "$SB/run.err")" ;;
		refused) refused "$rc" || fail "$name: rc=$rc, want a refusal: $(tail -3 "$SB/run.err")" ;;
	esac
	n=$((n + 1))
done
echo "  ok: $n guests: prefixed SYSCALL runs and fails as the plain one, every other prefixed or illegal form is refused"

mut_host() { # NAME OLD NEW
	local src="$SB/fex_host_$1.cpp" bin="$SB/fex_host_$1"
	python3 -I - "$FEX_DIR/fex_host.cpp" "$src" "$2" "$3" <<'PY'
import pathlib, sys
src, dst, old, new = sys.argv[1:5]
s = pathlib.Path(src).read_text()
assert s.count(old) == 1, f"anchor matched {s.count(old)} times: {old!r}"
pathlib.Path(dst).write_text(s.replace(old, new, 1))
PY
	# shellcheck disable=SC2086
	eval c++ "$FLAGS" -I'"$FEX_DIR"' -I'"$MLDR"' -Wno-unused-parameter -fno-color-diagnostics \
		-o '"$bin"' '"$src"' '"$HOST_OUT/macho_map.o"' '"$HOST_OUT/gmem.o"' \
		'"$HOST_OUT/binder.o"' '"$HOST_OUT/guest_sys.o"' $LIBS 2>"$bin.log" || { cat "$bin.log"; exit 6; }
	codesign -s - -f "$bin" 2>/dev/null
}

mut_host opcode_unchecked 'else if (op != 0x80CD) die(' 'else if (0) die('
rc="$(run_guest "$SB/fex_host_opcode_unchecked" i386 "$SB/guests/i_int80_osize.bin")"
ran || fail "mutation opcode_unchecked not caught: 66 CD 80 did not write (rc=$rc)"
echo "  ok: mutation 'opcode_unchecked' caught (66 CD 80 reached the syscall, rc=$rc)"
mut_host syscall_steps_two 's.rip = s.gregs[FEXCore::X86State::REG_RCX];' 's.rip += 2;'
rc="$(run_guest "$SB/fex_host_syscall_steps_two" x86_64 "$SB/guests/x_syscall_rexw.bin")"
[ "$rc" != 7 ] || fail "mutation syscall_steps_two not caught: 48 0F 05 still exits 7"
echo "  ok: mutation 'syscall_steps_two' caught (48 0F 05 resumed inside the instruction, rc=$rc)"
fails_as() { # NAME RC: the defect must turn the failing 48 0F 05 into this exit status
	rc="$(run_guest "$SB/fex_host_$1" x86_64 "$SB/guests/x_fail_rexw.bin")"
	[ "$rc" = "$2" ] || fail "mutation $1 not caught: x_fail_rexw rc=$rc, want $2: $(tail -3 "$SB/run.err")"
	echo "  ok: mutation '$1' caught (failing 48 0F 05 exits $rc)"
}
mut_host error_steps_two 's.rip = s.gregs[FEXCore::X86State::REG_RCX];' 's.rip = r.err ? s.rip + 2 : s.gregs[FEXCore::X86State::REG_RCX];'
fails_as error_steps_two 4
mut_host error_carry_clear 'set_carry(r.err != 0);' 'set_carry(false);'
fails_as error_carry_clear 3
echo "fex_prefix OK"

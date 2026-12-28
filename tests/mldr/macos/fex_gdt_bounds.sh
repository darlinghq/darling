#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Regression test for FEX host GDT/LDT table sizing vs LoadSegmentDescriptor OffsetMask (0xfff8).
# Verifies high/edge GDT/LDT selectors (0x4000, 0x0000, 0x0100, 0x0104, 0xfff8, 0xfffc, 0xffff) resolve to zero base without
# reading past the table, and a mutation shrinking kGdtEntries to 32 faults on the trailing guard page.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
FEX_DIR="$REPO/src/startup/mldr/emu/fex/macos"
MLDR="$REPO/src/startup/mldr/macos"
FEX_OUT="${FEX_OUT:-$REPO/build-macos/fex}"
OUT="${OUT:-$REPO/build-macos/tests}"
SB="$OUT/fex_gdt_bounds"
HOST_OUT="${HOST_OUT:-$SB/host}"
mkdir -p "$SB/guests" "$HOST_OUT"

BUILD_ONLY=1 OUT="$FEX_OUT" HOST_OUT="$HOST_OUT" "$FEX_DIR/run.sh"
B="$FEX_OUT/build"
HOST="$HOST_OUT/fex_host"
FLAGS="$(ninja -C "$B" -t commands FEXCore | grep 'Interface/Core/Core.cpp$' | sed -e 's|^[^ ]* ||' -e 's| -MD .*||' || true)"
[ -n "$FLAGS" ] || { echo "FAIL: cannot read FEXCore compile flags from $B"; exit 2; }
LIBS="$(find "$B" -name '*.a' ! -name 'libJemallocLibs.a' | sort | tr '\n' ' ')"

python3 -I - "$SB/guests" <<'PY'
import pathlib, struct, sys

out = pathlib.Path(sys.argv[1])
sentinel = 0xCAFEBABE
selectors = (0x4000, 0x0000, 0x0100, 0x0104, 0xfff8, 0xfffc, 0xffff)

# Thin i386 Mach-O: __PAGEZERO (0..0x1000), __TEXT (0x1000..0x2000, code at 0x1200), __DATA (0x2000, sentinel).
base, code_off, data_va = 0x1000, 0x200, 0x2000
i386_code = bytearray()
fail_jumps = []
for sel in selectors:
    i386_code += b"\x66\xB8" + struct.pack("<H", sel)  # mov ax, sel
    i386_code += b"\x8E\xD8"                           # mov ds, ax
    i386_code += b"\x8E\xC0"                           # mov es, ax
    i386_code += b"\x8E\xE0"                           # mov fs, ax
    i386_code += b"\x8E\xE8"                           # mov gs, ax
    for pfx in (b"\x3E", b"\x26", b"\x64", b"\x65"):   # ds:, es:, fs:, gs:
        i386_code += pfx + b"\xA1" + struct.pack("<I", data_va)  # mov eax, [pfx:data_va]
        i386_code += b"\x3D" + struct.pack("<I", sentinel)       # cmp eax, sentinel
        i386_code += b"\x0F\x85\x00\x00\x00\x00"                 # jne fail (rel32)
        fail_jumps.append(len(i386_code) - 4)
# exit(0)
i386_code += b"\x6A\x00\x6A\x00\xB8\x01\x00\x00\x00\xCD\x80"
fail_off = len(i386_code)
# exit(42)
i386_code += b"\x6A\x2A\x6A\x00\xB8\x01\x00\x00\x00\xCD\x80"
for pos in fail_jumps:
    struct.pack_into("<i", i386_code, pos, fail_off - (pos + 4))
assert len(i386_code) <= 0x1000 - code_off
def seg32(name, vm, vs, fo, fs, mp, ip):
    return struct.pack("<II16s8I", 1, 56, name.encode().ljust(16, b"\0"), vm, vs, fo, fs, mp, ip, 0, 0)
thread = struct.pack("<IIII16I", 5, 80, 1, 16, *([0] * 10 + [base + code_off] + [0] * 5))
cmds = (seg32("__PAGEZERO", 0, 0x1000, 0, 0, 0, 0)
        + seg32("__TEXT", base, 0x1000, 0, 0x1000, 7, 5)
        + seg32("__DATA", data_va, 0x1000, 0x1000, 0x100, 7, 3) + thread)
hdr = struct.pack("<7I", 0xFEEDFACE, 7, 3, 2, 4, len(cmds), 1)
assert len(hdr) + len(cmds) <= code_off
text = (hdr + cmds).ljust(code_off, b"\0") + bytes(i386_code).ljust(0x1000 - code_off, b"\xCC")
data = struct.pack("<I", sentinel).ljust(0x100, b"\0")
(out / "i386_gdt.bin").write_bytes(text + data)

# x86_64 flat guests: 64-bit MOVSegOp rejects high selectors with #GP (trap 13) at rip 0x10004.
for name, op in (("x64_ds_gp.bin", b"\x8E\xD8"), ("x64_fs_gp.bin", b"\x8E\xE0")):
    code = b"\x66\xB8" + struct.pack("<H", 0x4000) + op + b"\x0F\x0B"
    img = bytearray(0x200)
    img[:len(code)] = code
    (out / name).write_bytes(img)
PY

run_guest() { # BIN MODE GUEST PFX
	local bin="$1" mode="$2" guest="$3" pfx="$4" rc=0
	perl -e 'alarm 20; exec @ARGV' "$bin" --mode "$mode" "$guest" >"$pfx.out" 2>"$pfx.err" || rc=$?
	echo "$rc"
}

rc="$(run_guest "$HOST" i386 "$SB/guests/i386_gdt.bin" "$SB/i386_gdt")"
{ [ "$rc" = 0 ] && grep -q '^fex_host: host arch=arm64 rosetta_translated=0$' "$SB/i386_gdt.err" && grep -q 'translated_blocks=[1-9]' "$SB/i386_gdt.err"; } || {
	echo "FAIL: i386_gdt rc=$rc: $(tail -5 "$SB/i386_gdt.err")"; exit 4;
}
for name in x64_ds_gp x64_fs_gp; do
	rc="$(run_guest "$HOST" x86_64 "$SB/guests/$name.bin" "$SB/$name")"
	{ [ "$rc" = 70 ] && grep -q '^fex_host: host arch=arm64 rosetta_translated=0$' "$SB/$name.err" && grep -q '^fex_host: guest exception: trap 13 signal 11 si_code 128 at guest rip 0x10004 ' "$SB/$name.err"; } || {
		echo "FAIL: $name expected #GP trap 13 at rip 0x10004 (rc=$rc): $(tail -5 "$SB/$name.err")"; exit 4;
	}
done
echo "  ok: i386 selectors (0x4000, 0x0000, 0x0100, 0x0104, 0xfff8, 0xfffc, 0xffff) on ds/es/fs/gs resolved base=0; x86_64 ds/fs=0x4000 raised #GP at rip 0x10004"

# Mutation: shrink kGdtEntries from 8192 to 32 (kGdtBytes = 16 KiB) so selector 0x4000 hits PROT_NONE guard page.
MSRC="$SB/fex_host_gdt32.cpp"
MBIN="$SB/fex_host_gdt32"
cp "$FEX_DIR/fex_host.cpp" "$MSRC"
python3 -I -c 'import sys, pathlib; p = pathlib.Path(sys.argv[1]); s = p.read_text(); old = "constexpr size_t kGdtEntries = 8192;"; assert s.count(old) == 1; p.write_text(s.replace(old, "constexpr size_t kGdtEntries = 32;", 1))' "$MSRC"
cmp -s "$FEX_DIR/fex_host.cpp" "$MSRC" && { echo "FAIL: mutation gdt32 changed nothing"; exit 6; }
# shellcheck disable=SC2086
eval c++ "$FLAGS" -I'"$FEX_DIR"' -I'"$MLDR"' -Wno-unused-parameter -fno-color-diagnostics \
	-o '"$MBIN"' '"$MSRC"' '"$HOST_OUT/macho_map.o"' '"$HOST_OUT/gmem.o"' \
	'"$HOST_OUT/binder.o"' '"$HOST_OUT/guest_sys.o"' '"$HOST_OUT/winalloc.o"' $LIBS 2>"$MBIN.log" || { cat "$MBIN.log"; exit 6; }
codesign -s - -f "$MBIN"
rc="$(run_guest "$MBIN" i386 "$SB/guests/i386_gdt.bin" "$SB/m_gdt32")"
{ [ "$rc" = 70 ] && grep -q '^fex_host: guest memory fault: signal SIGBUS .*outside the guest window), pc in JIT code buffer: 1$' "$SB/m_gdt32.err"; } || {
	echo "FAIL: mutation gdt32 did not hit guard page as expected (rc=$rc): $(tail -5 "$SB/m_gdt32.err")"; exit 6;
}
echo "  ok: mutation 'gdt32' faulted as expected (rc=$rc)"
echo "fex_gdt_bounds OK"

#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Standalone i386 32-bit struct-layout BSD syscall test suite (no ld64 or libSystem export changes).
# Compiles abi32.c with clang -target i386-apple-macos10.6 -O2, packs __TEXT,__text into a thin i386 Mach-O,
# runs it under fex_host --mode i386, and runs 3 fast fex_host.cpp mutation probes.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
FEX_DIR="$REPO/src/startup/mldr/emu/fex/macos"
MLDR="$REPO/src/startup/mldr/macos"
FEX_OUT="${FEX_OUT:-$REPO/build-macos/fex}"
OUT="${OUT:-$REPO/build-macos/tests/fex_i386_abi}"
mkdir -p "$OUT/host" "$OUT/dir"
printf 'a\n' >"$OUT/dir/entry_a"
printf 'b\n' >"$OUT/dir/entry_b"
rm -f "$OUT/rw.bin"

if [ "${SKIP_FEX_BUILD:-0}" != 1 ]; then
	BUILD_ONLY=1 OUT="$FEX_OUT" HOST_OUT="$OUT/host" MLDR_DIR="$MLDR" "$FEX_DIR/run.sh"
fi
B="$FEX_OUT/build"
HOST="$OUT/host/fex_host"
if [ "${SKIP_FEX_BUILD:-0}" = 1 ]; then
	for f in macho_map gmem binder; do
		clang -arch arm64 -O2 -Wall -Wextra -Werror -fno-builtin -fno-stack-protector -ffreestanding \
			-I"$MLDR" -I"$REPO/src/startup/mldr" -c "$MLDR/$f.c" -o "$OUT/host/$f.o"
	done
	clang -arch arm64 -O2 -Wall -Wextra -Werror -I"$MLDR" -c "$MLDR/guest_sys.c" -o "$OUT/host/guest_sys.o"
	clang -O2 -Wall -Wextra -Werror -I"$MLDR" -c "$MLDR/winalloc.c" -o "$OUT/host/winalloc.o"
fi
FLAGS="$(ninja -C "$B" -t commands FEXCore | grep 'Interface/Core/Core.cpp$' | sed -e 's|^[^ ]* ||' -e 's| -MD .*||' || true)"
[ -n "$FLAGS" ] || { echo "FAIL: cannot read FEXCore compile flags from $B"; exit 2; }
LIBS="$(find "$B" -name '*.a' ! -name 'libJemallocLibs.a' | sort | tr '\n' ' ')"
if [ "${SKIP_FEX_BUILD:-0}" = 1 ]; then
	# shellcheck disable=SC2086
	eval c++ "$FLAGS" -I'"$FEX_DIR"' -I'"$MLDR"' -Wno-unused-parameter -fno-color-diagnostics \
		-o '"$HOST"' '"$FEX_DIR/fex_host.cpp"' '"$OUT/host/macho_map.o"' '"$OUT/host/gmem.o"' \
		'"$OUT/host/binder.o"' '"$OUT/host/guest_sys.o"' '"$OUT/host/winalloc.o"' $LIBS 2>"$OUT/host/host-build.log" || { cat "$OUT/host/host-build.log"; exit 1; }
	codesign -s - -f "$HOST" 2>/dev/null
fi

clang -target i386-apple-macos10.6 -O2 -Wall -Wextra -Werror -ffreestanding -fno-builtin \
	-fno-stack-protector -fno-pic -fno-common -mno-sse -c "$HERE/i386guest/abi32.c" -o "$OUT/abi32.o"

python3 - "$OUT/abi32.o" "$OUT/abi32" <<'PY'
import struct, sys

data = open(sys.argv[1], "rb").read()
magic, cputype, cpusub, ftype, ncmds, sizeofcmds, flags = struct.unpack_from("<7I", data, 0)
assert magic == 0xFEEDFACE and cputype == 7 and ftype == 1, f"bad Mach-O obj: {magic:#x} {cputype} {ftype}"
seg_bytes = None
relocs = []
main_off = None
off = 28
base = 0x1000
code_off = 0x200
for _ in range(ncmds):
    cmd, cmdsize = struct.unpack_from("<2I", data, off)
    if cmd == 1:  # LC_SEGMENT
        seg_vmaddr, seg_vmsize, seg_foff, seg_fsz = struct.unpack_from("<4I", data, off + 24)
        assert seg_vmaddr == 0 and seg_bytes is None, "unexpected segment layout"
        seg_bytes = bytearray(data[seg_foff:seg_foff + seg_fsz])
        nsects = struct.unpack_from("<I", data, off + 48)[0]
        soff = off + 56
        for _ in range(nsects):
            sname, segname, addr, size, foff, align, reloff, nreloc, sflags = struct.unpack_from("<16s16s7I", data, soff)
            assert foff - seg_foff == addr, f"section {sname!r} offset mismatch"
            for r in range(nreloc):
                r_addr, r_info = struct.unpack_from("<II", data, reloff + r * 8)
                assert (r_addr & 0x80000000) == 0, f"scattered reloc unsupported: {r_addr:#x}"
                r_pcrel = (r_info >> 24) & 1
                r_len = (r_info >> 25) & 3
                r_ext = (r_info >> 27) & 1
                r_type = (r_info >> 28) & 15
                assert r_ext == 0 and r_type == 0 and r_len == 2, f"unsupported reloc: {r_info:#x}"
                if r_pcrel == 0:
                    relocs.append(addr + r_addr)
            soff += 68
    elif cmd == 2:  # LC_SYMTAB
        symoff, nsyms, stroff, strsize = struct.unpack_from("<4I", data, off + 8)
        for i in range(nsyms):
            n_strx, n_type, n_sect, n_desc, n_value = struct.unpack_from("<IBBHI", data, symoff + i * 12)
            name = data[stroff + n_strx:data.index(b"\0", stroff + n_strx)]
            if (n_type & 0x0E) == 0:
                raise AssertionError(f"undefined symbol in abi32.o: {name!r}")
            if name == b"_main":
                main_off = n_value
    off += cmdsize
assert seg_bytes is not None and main_off is not None, "missing LC_SEGMENT or _main"
for pos in relocs:
    val = struct.unpack_from("<I", seg_bytes, pos)[0]
    struct.pack_into("<I", seg_bytes, pos, val + base + code_off)

filesz = (code_off + len(seg_bytes) + 0xFFF) & ~0xFFF
def seg(name, vmaddr, vmsize, foff, fsz, maxp, initp):
    return struct.pack("<II16s8I", 1, 56, name.ljust(16, b"\0"), vmaddr, vmsize, foff, fsz, maxp, initp, 0, 0)
cmds = (seg(b"__PAGEZERO", 0, 0x1000, 0, 0, 0, 0)
        + seg(b"__TEXT", base, filesz, 0, filesz, 7, 5)
        + seg(b"__DATA", base + filesz, 0x1000, 0, 0, 7, 3)
        + struct.pack("<IIII16I", 5, 80, 1, 16, *([0] * 10 + [base + code_off + main_off] + [0] * 5)))
hdr = struct.pack("<7I", 0xFEEDFACE, 7, 3, 2, 4, len(cmds), 1)
assert len(hdr) + len(cmds) <= code_off
img = (hdr + cmds).ljust(code_off, b"\0") + bytes(seg_bytes)
img = img.ljust(filesz, b"\0")
open(sys.argv[2], "wb").write(img)
PY

run_abi() { # BIN OUT_PREFIX
	local bin="$1" pfx="$2" rc=0
	perl -e 'alarm 20; exec @ARGV' "$bin" --mode i386 "$OUT/abi32" "$OUT/dir" "$OUT/rw.bin" >"$pfx.out" 2>"$pfx.err" || rc=$?
	echo "$rc"
}

rc="$(run_abi "$HOST" "$OUT/abi32")"
if [ "$rc" != 0 ] || ! printf 'abi32 ok\n' | cmp -s - "$OUT/abi32.out"; then
	echo "FAIL: abi32 rc=$rc out='$(cat "$OUT/abi32.out")' err=$(tail -3 "$OUT/abi32.err")"
	exit 4
fi
grep -q "host arch=arm64 rosetta_translated=0" "$OUT/abi32.err" || { echo "FAIL: not native arm64"; exit 4; }
echo "  ok: abi32 passed all checks (rc=0, native arm64)"

mut_probe() { # NAME WANT_RC PY_SUB
	local name="$1" want="$2" py="$3" src="$OUT/fex_host_$1.cpp" bin="$OUT/fex_host_$1" rc=0
	cp "$FEX_DIR/fex_host.cpp" "$src"
	python3 -c "$py" "$src"
	cmp -s "$FEX_DIR/fex_host.cpp" "$src" && { echo "FAIL: mutation $name changed nothing"; exit 6; }
	# shellcheck disable=SC2086
	eval c++ "$FLAGS" -I'"$FEX_DIR"' -I'"$MLDR"' -Wno-unused-parameter -fno-color-diagnostics \
		-o '"$bin"' '"$src"' '"$OUT/host/macho_map.o"' '"$OUT/host/gmem.o"' \
		'"$OUT/host/binder.o"' '"$OUT/host/guest_sys.o"' '"$OUT/host/winalloc.o"' $LIBS 2>"$bin.log" || { cat "$bin.log"; exit 6; }
	codesign -s - -f "$bin" 2>/dev/null
	rm -f "$OUT/rw.bin"
	rc="$(run_abi "$bin" "$OUT/m_$name")"
	[ "$rc" = "$want" ] || { echo "FAIL: mutation $name gave rc=$rc (want $want): $(tail -2 "$OUT/m_$name.err")"; exit 6; }
	echo "  ok: mutation '$name' caught (rc=$rc)"
}

mut_probe rusage_canary_overrun 51 \
	'import sys,pathlib; p=pathlib.Path(sys.argv[1]); s=p.read_text(); s1=s.replace("if (!write_guest_mem(a1 + 16, fields, sizeof fields)) err = EFAULT;", "if (!write_guest_mem(a1 + 16, fields, sizeof fields)) err = EFAULT; memset(guest_ptr(a1 + 72, 1), 0, 1);", 1); assert s1!=s; p.write_text(s1)'

mut_probe iov_no_overflow_check 40 \
	'import sys,pathlib; p=pathlib.Path(sys.argv[1]); s=p.read_text(); s1=s.replace("if (len > limit - total) {", "if (0) {", 1); assert s1!=s; p.write_text(s1)'

mut_probe basep_4byte_check 101 \
	'import sys,pathlib; p=pathlib.Path(sys.argv[1]); s=p.read_text(); s1=s.replace("guest_ok(a3, sizeof(int64_t), GMEM_PROT_WRITE)", "guest_ok(a3, 4, GMEM_PROT_WRITE)", 1).replace("!write_guest_mem(a3, &pos, sizeof pos)", "[&] { GuestMemAccess ma(a3, 4, GMEM_PROT_WRITE); memcpy(guest_ptr(a3, sizeof pos), &pos, sizeof pos); return false; }()", 1); assert s1!=s; p.write_text(s1)'

echo "fex_i386_abi OK"

# Copyright (C) 2026 Lubos Dolezel
# Build the classic program and its resource fork without launching it.
set -eu
here=$(dirname "$(realpath "$0")")
out=$(realpath -m "$1")
tool=m68k-elf
if ! command -v "$tool-as" >/dev/null; then
    tool="$HOME/opt/m68k-toolchain/bin/m68k-elf"
fi
if ! command -v "$tool-as" >/dev/null; then
    tool=m68k-linux-gnu
fi
if ! command -v "$tool-as" >/dev/null; then
    exit 77
fi
mkdir -p "$out"
for segment in 0 1; do
    source="$here/code$segment.s"
    if [ "$segment" = 0 ]; then
        source="$here/../scrap1/code0.s"
    fi
    "$tool-as" -m68030 --register-prefix-optional -I "$here/../scrap1" -o "$out/code$segment.o" "$source"
    "$tool-ld" -Ttext=0 --entry=0 -o "$out/code$segment.elf" "$out/code$segment.o"
    "$tool-objcopy" -O binary -j .text "$out/code$segment.elf" "$out/code$segment.bin"
done
python3 -B -I "$here/../common/mkrsrc.py" "$out/scrap2.rsrc" CODE:0="$out/code0.bin" CODE:1:0x20="$out/code1.bin" \
    "SIZE:-1=hex:00800008000000060000"
: > "$out/scrap2"

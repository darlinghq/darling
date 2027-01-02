#!/bin/sh
# Copyright (C) 2027 Lubos Dolezel
set -eu
host=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
root=$(CDPATH= cd -- "$host/../.." && pwd)
work=$(CDPATH= cd -- "$root/../../work" && pwd)
out="$work/tmp/colorsync-host"
mode=${1:-all}
mkdir -p "$out"
export TMPDIR="$out"
ulimit -c 0

build() {
    program=$1
    shift
    "$host/build.sh" "$out" "$out/$program" "$host/$program.c" "$@"
}

if [ "$mode" != --leak ]; then
    for name in ICCProfileTest ICCBuilderTest; do
        "${CC:-clang}" -std=c11 -O2 -Wall -Wextra -Wno-deprecated-declarations -I"$root/src" -I"$host" \
            "$root/tests/$name.c" "$root/src/ICCProfile.c" "$root/src/ICCBuilder.c" \
            -lcrypto -lm -o "$out/$name"
        timeout 60 "$out/$name" > "$out/$name.txt"
        tail -n 2 "$out/$name.txt"
    done
    for name in ColorSyncAccuracy ColorSyncLayouts ColorSyncPCSTest ColorSyncMacCompatibility; do
        build "$name"
        timeout 60 "$out/$name" > "$out/$name.txt"
        tail -n 2 "$out/$name.txt"
    done
    build ColorSyncInstallTest -Wl,--wrap=getenv,--wrap=open
    timeout 60 "$out/ColorSyncInstallTest" "$out"
    build ColorSyncRobustness -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all
    ASAN_OPTIONS=quarantine_size_mb=16:detect_leaks=0 timeout 60 "$out/ColorSyncRobustness" 200000
    for name in ColorSyncMacCompatibility ColorSyncLayouts; do
        build "$name" -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all
        ASAN_OPTIONS=quarantine_size_mb=16:detect_leaks=0 timeout 60 "$out/$name"
    done
    if python3 -c 'from PIL import ImageCms'; then
        mkdir -p "$out/pillow"
        build ColorSyncBlackBox
        timeout 60 "$out/ColorSyncBlackBox" "$out/pillow"
        timeout 60 python3 "$host/black_box.py" "$out/pillow" > "$out/ImageCms.txt"
        tail -n 3 "$out/ImageCms.txt"
    fi
    build ColorSyncBench -O3
    timeout 60 "$out/ColorSyncBench" > "$work/bench.txt"
    cat "$work/bench.txt"
fi

if [ "$mode" != --no-leak ]; then
    build ColorSyncRobustness -g -O1 -fsanitize=leak
    timeout 60 "$out/ColorSyncRobustness" 2000
    build ColorSyncMacCompatibility -g -O1 -fsanitize=leak
    timeout 60 "$out/ColorSyncMacCompatibility"
fi

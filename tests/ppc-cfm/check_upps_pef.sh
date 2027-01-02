#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2027 Lubos Dolezel
# Usage: check_upps_pef.sh <make_pef_cfm_fixture> <output directory>
# The procedure pointers that fixture_upps.h gives to the libraries of one manager each, on both PowerPC cores.
set -euo pipefail

make_fixture=$(realpath "$1")
out=$(realpath -m "$2")
mkdir -p "$out"
"$make_fixture" upps "$out/upps.pef"
for core in interpreter jit; do
	DARLING_PPC_CORE="$core" timeout -s KILL 120 darling shell \
		/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$out/upps.pef" </dev/null >"$out/$core.bin" 2>"$out/$core.err"
	python3 -I - "$out/$core.bin" <<'PY'
import struct
import sys

names = ('FindByContent', 'KeychainLib', 'HTMLRenderingLib', 'Textension', 'ColorPickerLib', 'PowerMgrLib', 'DisplayLib68k',
         'URLAccessLib', 'FontManager', 'ColorSyncLib', 'Translation', 'CollectionsLib', 'FoldersLib', 'DebugLib', 'MPLibrary', 'NSLPPCLib')
with open(sys.argv[1], 'rb') as stream:
    data = stream.read()
if len(data) != 4 + 8 * len(names):
    sys.exit(f'FAIL: {len(data)} bytes of results')
words = struct.unpack(f'>{1 + 2 * len(names)}I', data)
failed = words[0] != 0x33
if failed:
    print(f'FAIL: the task ended with {words[0]:#x}')
for i, name in enumerate(names):
    expected = (i + 1, 0x100 + 16 * i if i < 13 else 0x777 + i - 13)
    got = words[1 + 2 * i:3 + 2 * i]
    if got != expected:
        failed = True
        print(f'FAIL: {name}: calls and first parameter {got}, expected {expected}')
sys.exit(failed)
PY
	echo "PASS: $core: the procedures of 16 libraries"
done

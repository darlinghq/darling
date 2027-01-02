#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2027 Lubos Dolezel
# Usage: check_osa_pef.sh <make_pef_cfm_fixture> <output directory>
set -euo pipefail

make_fixture=$(realpath "$1")
out=$(realpath -m "$2")
mkdir -p "$out"
"$make_fixture" osa "$out/osa.pef"
for core in interpreter jit; do
	DARLING_PPC_CORE="$core" timeout -s KILL 120 darling shell \
		/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$out/osa.pef" </dev/null >"$out/$core.bin" 2>"$out/$core.err"
	python3 -I - "$out/$core.bin" <<'PY'
import struct
import sys

with open(sys.argv[1], 'rb') as stream:
    data = stream.read()
expected = (0, 0, 0, 0, 0, 0, 0x35000000, 0, 0, 0, 0, 0,
            -1753, 0, 0, 0, 0, 0, 0, 1, 0x137, 0x246, int.from_bytes(b'aevt', 'big'), 0x1043)
actual = struct.unpack('>24i', data) if len(data) == 96 else data
if actual != expected:
    sys.exit(f'FAIL: OSA results {actual!r}, expected {expected!r}')
PY
	echo "PASS: $core: AppleScriptLib compile, execute, display, error, storage, component call and callbacks"
done

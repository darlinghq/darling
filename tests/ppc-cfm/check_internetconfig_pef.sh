#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Runs the Internet Config fixture (fixture_internetconfig.h) through the installed LaunchCFMApp on both ppc cores (the
# interpreter and the JIT) and checks the 24 bytes it writes. The application imports its Internet Config calls from
# InternetConfigLib, or (the second run) ICAp;InternetConfigLib. It opens a URL of a scheme nothing handles, so no program is started. Needs a Darling with DARLING_PPC
# and the `darling` command on PATH (DPREFIX set).
#
#   check_internetconfig_pef.sh <make_fixture, built from make_fixture.c> <output directory>
#
# The output is six big-endian words: ICStart 0, ICFindConfigFile 0, ICGetPref of a key that is not there icPrefNotFoundErr
# (-666), ICLaunchURL icPrefNotFoundErr, ICStop 0, the end of the URL 10.
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
mkdir -p "$OUT"
fail=0
for name in internetconfig internetconfig-icap; do
"$MAKE" $name "$OUT/$name.pef"
for core in interpreter jit; do
	DARLING_PPC_CORE=$core darling shell /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/$name.pef" </dev/null > "$OUT/${name}_$core.bin" 2> "$OUT/${name}_$core.err" || {
		echo "FAIL: $name: $core: LaunchCFMApp exited with $?"; head -3 "$OUT/${name}_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/${name}_$core.bin" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
sys.exit(0 if len(d) == 24 and struct.unpack(">6i", d) == (0, 0, -666, -666, 0, 10) else 1)
PY
	then echo "PASS: $name: $core: the Internet Config imports resolved and the calls returned the expected results"
	else echo "FAIL: $name: $core: unexpected output"; od -An -tx1 "$OUT/${name}_$core.bin"; fail=1; fi
done
done
exit $fail

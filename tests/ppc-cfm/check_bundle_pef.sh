#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# The main bundle of a classic application that is started by exec is the application's own (the folder that holds it for a
# program that is not in a bundle), not the launcher's: execve of a PEF container passes the application's path to LaunchCFMApp in the
# environment variable CFProcessPath, as LaunchServices does, and Core Foundation takes the process path from it; for a path relative
# to the current directory ("./bundle.pef") LaunchCFMApp sets it to the absolute path. The fixture
# (fixture_bundle.h) writes the path of its main bundle. Needs a Darling with DARLING_PPC and the `darling` command on PATH
# (DPREFIX set).
#
#   check_bundle_pef.sh <make_fixture, built from make_fixture.c> <output directory>
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
mkdir -p "$OUT"
"$MAKE" bundle "$OUT/bundle.pef"
chmod +x "$OUT/bundle.pef"
check() {
	local how=$1 rc=0
	shift
	timeout -s KILL 120 darling shell "$@" </dev/null > "$OUT/bundle.bin" 2> "$OUT/bundle.err" || rc=$?
	if [ $rc -ne 0 ]; then echo "FAIL ($how): the fixture exited with $rc"; head -3 "$OUT/bundle.err"; return 1; fi
	python3 -I - "$OUT/bundle.bin" "$OUT" "$how" <<'PY'
import sys
data = open(sys.argv[1], "rb").read()
path = data.split(b"\0", 1)[0].decode("utf-8", "replace")
want = "/Volumes/SystemRoot" + sys.argv[2]
if len(data) != 1024:
    print("FAIL (%s): %d bytes written, expected 1024" % (sys.argv[3], len(data))); sys.exit(1)
if path.rstrip("/") == want.rstrip("/"):
    print("PASS (%s): the main bundle of the application is the folder that holds it (%s)" % (sys.argv[3], path))
else:
    print("FAIL (%s): the main bundle is %s, expected %s" % (sys.argv[3], path, want)); sys.exit(1)
PY
}
status=0
check "absolute path" "/Volumes/SystemRoot$OUT/bundle.pef" || status=1
check "relative path" /bin/sh -c "cd '/Volumes/SystemRoot$OUT' && ./bundle.pef" || status=1
exit $status

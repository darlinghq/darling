#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Darling extension (on macOS exec of a classic application fails and LaunchServices uses LaunchCFMApp): execve, posix_spawn and
# /bin/sh -c start a PEF container, a MacBinary application, or a file whose resource fork has cfrg 0 or CODE 0, through the
# installed LaunchCFMApp; and what is not a classic application is left alone (exec_classic.c). Needs a Darling with DARLING_PPC and
# the `darling` command on PATH (DPREFIX set).
#
#   check_exec_classic.sh <make_fixture, built from make_fixture.c> <exec_classic, built for the guest from exec_classic.c>
#                         <output directory> [launcher|nolauncher]
#
# nolauncher is for a Darling where LaunchCFMApp is not installed (a build without DARLING_PPC): nothing is started through it.
set -eu
MAKE=$(realpath "$1")
PROG=$(realpath "$2")
OUT=$(realpath -m "$3")
MODE=${4:-launcher}
mkdir -p "$OUT/work"
"$MAKE" hello "$OUT/hello.pef"
"$MAKE" missing-lib "$OUT/missing-lib.pef"
rc=0
timeout -s KILL 600 darling shell "/Volumes/SystemRoot$PROG" "/Volumes/SystemRoot$OUT/work" "/Volumes/SystemRoot$OUT/hello.pef" \
	"/Volumes/SystemRoot$OUT/missing-lib.pef" "$MODE" </dev/null > "$OUT/exec_classic.txt" 2>&1 || rc=$?
grep -h "^FAIL" -A1 "$OUT/exec_classic.txt" || true
tail -1 "$OUT/exec_classic.txt"
exit $rc

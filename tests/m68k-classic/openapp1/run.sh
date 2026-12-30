#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# open(1) with a classic application named by a relative path: "open -a ./Program" and "open document -a folder/Program". A classic
# application is a single file of Finder type 'APPL' (here the pure 68k program a5base1, which writes A5BASE1.result into its folder
# and ends). A file of another type is not one. Needs no window system.
#
#   run.sh <scratch directory>      M68K_TC_PREFIX as build.sh
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory>}")
mkdir -p "$WORK/build" "$WORK/apps"
"$HERE/../a5base1/build.sh" "$WORK/build" > /dev/null
python3 -B -I - "$WORK" <<'PY'
import os, sys
work = sys.argv[1]
fork = open(os.path.join(work, "build", "a5base1.rsrc"), "rb").read()
for name, kind in (("Classic Program", b"APPL"), ("Not A Program", b"TEXT")):
    path = os.path.join(work, "apps", name)
    open(path, "wb").close()
    os.setxattr(path, "user.com.apple.ResourceFork", fork)
    os.setxattr(path, "user.com.apple.FinderInfo", kind + b"TEST" + bytes(24))
open(os.path.join(work, "apps", "a document.txt"), "w").write("text\n")
PY
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
fail=0
# check NAME FOLDER OPEN-ARGUMENTS...: open succeeds and the program runs
check() {
	local name=$1 folder=$2
	shift 2
	rm -f "$WORK/apps/A5BASE1.result"
	if ! timeout 90 darling shell /bin/sh -c 'cd "$1" && shift && exec /usr/bin/open "$@"' sh "/Volumes/SystemRoot$folder" "$@" \
			> "$WORK/open.log" 2>&1 < /dev/null; then
		echo "FAIL: openapp1: $name: open failed: $(head -c 300 "$WORK/open.log")"
		fail=1
		return
	fi
	for i in $(seq 600); do [ -s "$WORK/apps/A5BASE1.result" ] && return; sleep 0.1; done
	echo "FAIL: openapp1: $name: the program did not run"
	fail=1
}
check "-a ./Program" "$WORK/apps" -a "./Classic Program"
check "document -a folder/Program" "$WORK" "apps/a document.txt" -a "apps/Classic Program"
rm -f "$WORK/apps/A5BASE1.result"
if timeout 90 darling shell /bin/sh -c 'cd "$1" && exec /usr/bin/open -a "./Not A Program"' sh "/Volumes/SystemRoot$WORK/apps" \
		> "$WORK/open.log" 2>&1 < /dev/null; then
	echo "FAIL: openapp1: a file of type TEXT was taken for an application"
	fail=1
fi
[ $fail = 0 ] && echo "PASS: openapp1"
exit $fail

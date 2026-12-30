#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# The documents of a 68k program that takes no high-level events, end to end through open(1): it gets them as its application
# parameters (GetAppParms' Finder information), with a working directory and the file type of each. Contract: Inside Macintosh: Files,
# "Introduction to File Management", GetAppParms and the Finder information.
#   run.sh <scratch directory>          M68K_TC_PREFIX as build.sh
# Needs a Darling with DARLING_PPC and `darling` on PATH. Needs no window system. Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory>}")
mkdir -p "$WORK/build" "$WORK/app" "$WORK/docs"
"$HERE/build.sh" "$WORK/build" > /dev/null
python3 -B -I - "$WORK" <<'PY'
import os, sys
work = sys.argv[1]
path = os.path.join(work, "app", "appfiles1")
open(path, "wb").close()
os.setxattr(path, "user.com.apple.ResourceFork", open(os.path.join(work, "build", "appfiles1.rsrc"), "rb").read())
os.setxattr(path, "user.com.apple.FinderInfo", b"APPLTEST" + bytes(24))
for name, text in (("first.txt", b"FIRSTDOC"), ("second one", b"SECONDDC"), ("third", b"THIRDDOC")):
	open(os.path.join(work, "docs", name), "wb").write(text)
	os.setxattr(os.path.join(work, "docs", name), "user.com.apple.FinderInfo", b"TEXTTEST" + bytes(24))
PY
rm -f "$WORK/app/APPFILES1.result"
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
opendocs() {
	timeout 90 darling shell /bin/sh -c 'cd "$1" && shift && exec /usr/bin/open -a ../app/appfiles1 "$@"' sh "/Volumes/SystemRoot$WORK/docs" "$@" \
		< /dev/null > "$WORK/open.log" 2>&1 || { echo "FAIL: appfiles1: open: $(head -c 300 "$WORK/open.log")"; exit 1; }
}
opendocs first.txt "second one" third
for i in $(seq 900); do [ "$(stat -c %s "$WORK/app/APPFILES1.result" 2> /dev/null)" = 192 ] && break; sleep 0.1; done
python3 -B -I - "$WORK/app/APPFILES1.result" <<'PY'
import struct, sys
try:
	r = open(sys.argv[1], "rb").read()
except OSError:
	sys.exit("FAIL: appfiles1: no result")
if len(r) != 192:
	sys.exit("FAIL: appfiles1: the result is %d bytes" % len(r))
magic, message, count = struct.unpack(">4shh", r[:8])
got = []
for i in range(min(count, 4)):
	opened, kind, text, name = struct.unpack(">h4s8s32s", r[8 + 46 * i:54 + 46 * i])
	got.append((opened, kind, text, name[1:1 + name[0]]))
want = [(0, b"TEXT", b"FIRSTDOC", b"first.txt"), (0, b"TEXT", b"SECONDDC", b"second one"), (0, b"TEXT", b"THIRDDOC", b"third")]
if (magic, message, count) != (b"APF1", 0, 3) or got != want:
	sys.exit("FAIL: appfiles1: magic %r, message %d, count %d, %r" % (magic, message, count, got))
print("PASS: appfiles1")
PY
# the same for a PowerPC program (tests/ppc-cfm/fixture_appfiles.h), started with its documents by the launcher itself
"${HOSTCC:-cc}" -O1 -o "$WORK/build/make_fixture" "$HERE/../../ppc-cfm/make_fixture.c"
"$HERE/../../ppc-cfm/check_appfiles_pef.sh" "$WORK/build/make_fixture" "$WORK/ppc"

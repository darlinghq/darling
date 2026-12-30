#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# "Open documents" in a 68k program, end to end through open(1): two documents at launch, then one more while the program runs. The
# program asks for each as a file specification (typeFSS, coerced from the event's file URL), opens it and reads it. It also counts
# "open application" events: a launch with documents sends none. Contract: Inside Macintosh: Interapplication Communication, "Handling
# the Open Documents Event"; Launch Services Programming Guide.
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
path = os.path.join(work, "app", "odoc1")
open(path, "wb").close()
os.setxattr(path, "user.com.apple.ResourceFork", open(os.path.join(work, "build", "odoc1.rsrc"), "rb").read())
os.setxattr(path, "user.com.apple.FinderInfo", b"APPLTEST" + bytes(24))
for name, text in (("first.txt", b"FIRSTDOC"), ("second one", b"SECONDDC"), ("third", b"THIRDDOC")):
	open(os.path.join(work, "docs", name), "wb").write(text)
PY
rm -f "$WORK/app/ODOC1.result"
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
opendocs() {
	timeout 90 darling shell /bin/sh -c 'cd "$1" && shift && exec /usr/bin/open -a ../app/odoc1 "$@"' sh "/Volumes/SystemRoot$WORK/docs" "$@" \
		< /dev/null > "$WORK/open.log" 2>&1 || { echo "FAIL: odoc1: open: $(head -c 300 "$WORK/open.log")"; exit 1; }
}
# wait_items N: until the result names N documents
wait_items() {
	for i in $(seq 900); do
		python3 -B -I -c 'import struct,sys
r = open(sys.argv[1], "rb").read()
sys.exit(0 if len(r) == 188 and struct.unpack(">h", r[6:8])[0] >= int(sys.argv[2]) else 1)' "$WORK/app/ODOC1.result" "$1" 2> /dev/null && return
		sleep 0.1
	done
	echo "FAIL: odoc1: the program did not record $1 documents"
}
opendocs first.txt "second one"
wait_items 2
opendocs third
wait_items 3
python3 -B -I - "$WORK/app/ODOC1.result" <<'PY'
import struct, sys
try:
	r = open(sys.argv[1], "rb").read()
except OSError:
	sys.exit("FAIL: odoc1: no result")
if len(r) != 188:
	sys.exit("FAIL: odoc1: the result is %d bytes" % len(r))
magic, events, items, err = struct.unpack(">4shhh", r[:10])
got = []
for i in range(min(items, 4)):
	get, opened, text, name = struct.unpack(">hh8s32s", r[10 + 44 * i:54 + 44 * i])
	got.append((get, opened, text, name[1:1 + name[0]]))
want = [(0, 0, b"FIRSTDOC", b"first.txt"), (0, 0, b"SECONDDC", b"second one"), (0, 0, b"THIRDDOC", b"third")]
oapp = struct.unpack(">h", r[186:188])[0]
if (magic, events, items, err, oapp) != (b"ODC1", 2, 3, 0, 0) or got != want:
	sys.exit("FAIL: odoc1: magic %r, events %d, items %d, error %d, oapp %d, %r" % (magic, events, items, err, oapp, got))
print("PASS: odoc1")
PY
# the same for a PowerPC program (tests/ppc-cfm/fixture_odoc.h)
"${HOSTCC:-cc}" -O1 -o "$WORK/build/make_fixture" "$HERE/../../ppc-cfm/make_fixture.c"
"$HERE/../../ppc-cfm/check_odoc_pef.sh" "$WORK/build/make_fixture" "$WORK/ppc"

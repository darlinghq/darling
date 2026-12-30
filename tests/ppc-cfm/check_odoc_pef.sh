#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# "Open documents" in a PowerPC Carbon program in a PEF container (fixture_odoc.h), end to end through open(1) on both ppc cores: two
# documents at launch, then one more while the program runs. Needs a Darling with ppc in DARLING_EMU_GUESTS and `darling` on PATH.
#   check_odoc_pef.sh <make_fixture, built from make_fixture.c> <output directory>
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
mkdir -p "$OUT/build" "$OUT/docs"
"$MAKE" odoc "$OUT/build/odoc.pef"
python3 -B -I - "$OUT" <<'PY'
import os, sys
for name, text in (("first.txt", b"FIRSTDOC"), ("second one", b"SECONDDC"), ("third", b"THIRDDOC")):
	open(os.path.join(sys.argv[1], "docs", name), "wb").write(text)
PY
# a resource fork with an empty 'carb' 0 resource: the program takes high-level events
python3 -B -I "$(dirname "$(realpath "$0")")/../m68k-classic/common/mkrsrc.py" "$OUT/build/odoc.rsrc" carb:0=hex:
fail=0
for core in interpreter jit; do
	app=$OUT/$core
	mkdir -p "$app"
	rm -f "$app/ODOC1.result"
	cp "$OUT/build/odoc.pef" "$app/odocpef"
	python3 -B -I - "$app/odocpef" "$OUT/build/odoc.rsrc" <<'PY'
import os, sys
os.setxattr(sys.argv[1], "user.com.apple.ResourceFork", open(sys.argv[2], "rb").read())
os.setxattr(sys.argv[1], "user.com.apple.FinderInfo", b"APPLTEST" + bytes(24))
PY
	darling shell true > /dev/null 2>&1 || sleep 3
	opendocs() {
		timeout 90 darling shell /bin/sh -c 'cd "$1" && app=$2 && shift 2 && DARLING_PPC_CORE='"$core"' exec /usr/bin/open -a "$app" "$@"' sh \
			"/Volumes/SystemRoot$OUT/docs" "/Volumes/SystemRoot$app/odocpef" "$@" < /dev/null > "$app/open.log" 2>&1
	}
	wait_items() {
		for i in $(seq 900); do
			python3 -B -I -c 'import struct,sys
r = open(sys.argv[1], "rb").read()
sys.exit(0 if len(r) == 186 and struct.unpack(">h", r[6:8])[0] >= int(sys.argv[2]) else 1)' "$app/ODOC1.result" "$1" 2> /dev/null && return
			sleep 0.1
		done
		return 1
	}
	if opendocs first.txt "second one" && wait_items 2 && opendocs third && wait_items 3 && python3 -B -I - "$app/ODOC1.result" <<'PY'
import struct, sys
r = open(sys.argv[1], "rb").read()
magic, events, items, err = struct.unpack(">4shhh", r[:10])
got = []
for i in range(min(items, 4)):
	get, opened, text, name = struct.unpack(">hh8s32s", r[10 + 44 * i:54 + 44 * i])
	got.append((get, opened, text, name[1:1 + name[0]]))
want = [(0, 0, b"FIRSTDOC", b"first.txt"), (0, 0, b"SECONDDC", b"second one"), (0, 0, b"THIRDDOC", b"third")]
if (magic, events, items, err) != (b"ODC1", 2, 3, 0) or got != want:
	sys.exit("magic %r, events %d, items %d, error %d, %r" % (magic, events, items, err, got))
PY
	then echo "PASS: odoc_pef_$core"
	else echo "FAIL: odoc_pef_$core: $(head -c 300 "$app/open.log")"; fail=1; fi
done
exit $fail

# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# check_result.py DIR MAGIC DATABYTES FORKLENGTH: the records first.result and second.result of macbin1 (68k) or the own-file PEF fixture
import os, struct, sys
work, mark, data_bytes, fork = sys.argv[1], sys.argv[2].encode(), sys.argv[3].encode(), int(sys.argv[4])
bad = 0
data_length = os.path.getsize(os.path.join(work, "data"))
for start, had in (("first", 0), ("second", 1)):
	r = open(os.path.join(work, start + ".result"), "rb").read()
	magic, info, kind, creator, dlen, rlen, derr, data, rerr, rdata, berr, beside, was, aerr = struct.unpack(">4sh4s4sIIh4sh4sh4shh", r[:44])
	want = [("magic", magic, mark), ("PBHGetFInfo", info, 0), ("type", kind, b"APPL"), ("creator", creator, b"MBN1"), ("data length", dlen, data_length),
		("data", (derr, data), (0, data_bytes)), ("resource fork", (rerr, rdata), (0, b"\0\0\1\0")), ("file beside", (berr, beside), (0, b"near")),
		("resource from before", was, had), ("AddResource", aerr, 0)]
	if start == "first":
		want.append(("resource fork length", rlen, fork))
	else:
		want.append(("resource fork grew", rlen > fork, True))
	for what, got, expected in want:
		if got != expected:
			print("FAIL: %s start: %s is %r, not %r" % (start, what, got, expected))
			bad += 1
sys.exit(1 if bad else 0)

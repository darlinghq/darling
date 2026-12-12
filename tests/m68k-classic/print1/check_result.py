#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record and the document of the Printing Manager fixture (print1): usage check_result.py RESULT EXIT_STATUS PDF.
The record is what PrError said after each call and the TPrint record that PrintDefault made (Inside Macintosh volume II, "The Printing
Manager"); the PDF is the document of the two pages, which must be a PDF of two pages of the paper of the record with an image of the page
each, 1-bit pages drawn as 8-bit gray: 7100 black pixels on page 1 (filled rectangles of 100 by 50 and 70 by 30, the second below line 342) and 596 on page 2 (the frame of a
rectangle of 200 by 100). Prints PASS or FAIL lines and exits 0 or 1."""
import re
import struct
import sys
import zlib

path, rc, pdf_path = sys.argv[1], int(sys.argv[2]), sys.argv[3]
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 154:
    bad.append("the result record is %d bytes, not 154 (the application did not reach its end)" % len(data))
else:
    magic = data[:4]
    (trap, e_open, e_default, valid, e_valid, e_opendoc, port, e_openpage, e_closepage, e_closedoc, e_close, e_nodoc, e_set, valid2,
     copies2) = struct.unpack(">15h", data[4:34])
    rec = data[34:154]
    if magic != b"PRT1":
        bad.append("bad magic %r" % magic)
    if trap != 1:
        bad.append("_PrGlue is not a trap of the system (its address is the unimplemented trap's)")
    for name, v in (("PrOpen", e_open), ("PrintDefault", e_default), ("PrValidate", e_valid), ("PrOpenDoc", e_opendoc),
                    ("PrOpenPage", e_openpage), ("PrClosePage", e_closepage), ("PrCloseDoc", e_closedoc), ("PrClose", e_close)):
        if v != 0:
            bad.append("PrError is %d after %s, not noErr" % (v, name))
    if e_nodoc == 0:
        bad.append("PrError is noErr after a PrOpenPage with no document open")
    if e_set != -5:
        bad.append("PrError is %d after PrSetError(-5)" % e_set)
    if (valid >> 8) != 0:
        bad.append("PrValidate of a record that PrintDefault made says it changed it (0x%04x)" % (valid & 0xFFFF))
    if (valid2 >> 8) != 1 or copies2 != 1:
        bad.append("PrValidate of a record with no copies gave 0x%04x and iCopies %d, not TRUE and 1" % (valid2 & 0xFFFF, copies2))
    if port != 1:
        bad.append("PrOpenDoc returned no printing port")
    (version, dev, vres, hres, p_top, p_left, p_bottom, p_right, r_top, r_left, r_bottom, r_right, wdev, page_v, page_h) = struct.unpack(">15h", rec[:30])
    first, last, ncopies = struct.unpack(">3h", rec[62:68])
    if (dev >> 8) != 3 or wdev != dev:
        bad.append("the device words are 0x%04x and 0x%04x, not the LaserWriter's 0x0300" % (dev & 0xFFFF, wdev & 0xFFFF))
    if (vres, hres) != (72, 72):
        bad.append("the resolution is %d by %d, not 72 by 72" % (vres, hres))
    if (p_top, p_left) != (0, 0) or p_right <= 0 or p_bottom <= 0:
        bad.append("rPage is (%d,%d,%d,%d), not a rectangle from (0,0)" % (p_top, p_left, p_bottom, p_right))
    if not (r_top <= 0 and r_left <= 0 and r_bottom >= p_bottom and r_right >= p_right):
        bad.append("rPaper (%d,%d,%d,%d) does not enclose rPage" % (r_top, r_left, r_bottom, r_right))
    if (page_v, page_h) not in ((1320, 1020), (1403, 992)):
        bad.append("the paper is %d by %d 120ths of an inch, not Letter or A4" % (page_v, page_h))
    if (first, last, ncopies) != (1, 9999, 1):
        bad.append("the job is pages %d to %d, %d copies, not 1 to 9999, 1" % (first, last, ncopies))

try:
    pdf = open(pdf_path, "rb").read()
except OSError:
    pdf = b""
if not pdf.startswith(b"%PDF"):
    bad.append("the document PRT1.pdf is missing or not a PDF (%d bytes)" % len(pdf))
else:
    pages = len(re.findall(rb"/Type\s*/Page(?![a-zA-Z])", pdf))
    if pages != 2:
        bad.append("the PDF has %d pages, not 2" % pages)
    blacks = []
    for m in re.finditer(rb"stream\r?\n", pdf):
        start = m.end()
        end = pdf.find(b"endstream", start)
        head = pdf[max(0, m.start() - 400):m.start()]
        if b"/Subtype" in head and b"/Image" in head[head.rfind(b"/Subtype"):] if b"/Subtype" in head else False:
            body = pdf[start:end]
            try:
                body = zlib.decompress(body)
            except zlib.error:
                pass
            # the pixels are 8-bit gray; a writer that gives each pixel several equal bytes is read by the number of bytes per pixel
            step = max(1, len(body) // (576 * 734))
            blacks.append(sum(1 for i in range(0, len(body) - step + 1, step) if not any(body[i:i + step])))
    if blacks[:2] != [7100, 596]:
        bad.append("the images of the pages have %s black pixels, not [7100, 596]" % blacks)
if bad:
    print("FAIL: print1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: print1")

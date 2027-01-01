#!/usr/bin/env python3
"""Decode the codes written by coreimage_qrcode (built in BIN) with zbarimg.

Usage: coreimage-qrcode.py BIN   (run on the host, DPREFIX set)
Copyright (C) 2026 Lubos Dolezel. GPL-3.0-or-later."""
import glob, os, shutil, subprocess, sys, tempfile

binary = os.path.abspath(sys.argv[1])
directory = tempfile.mkdtemp()
guest = "/Volumes/SystemRoot"
subprocess.run(["darling", "shell", guest + binary, guest + directory], check=True, timeout=300)
codes = glob.glob(directory + "/*.pgm")
bad = []
for code in codes:
    result = subprocess.run(["zbarimg", "-q", "--raw", "-Sbinary", code], capture_output=True, timeout=60)
    with open(code[:-3] + "msg", "rb") as message:
        if result.stdout != message.read():
            bad.append(os.path.basename(code))
shutil.rmtree(directory)
print("decoded %d of %d" % (len(codes) - len(bad), len(codes)), bad)
sys.exit(1 if bad or not codes else 0)

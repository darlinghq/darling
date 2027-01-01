# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Checks DFL1.result of the modal filter fixture: check_result.py <file> <exit status of the program>
import struct, sys

try:
    magic, storage, update, message, dialog, item = struct.unpack(">4sBBBBH", open(sys.argv[1], "rb").read()[:10])
except (OSError, struct.error) as e:
    print("FAIL: no result (%s), exit status %s" % (e, sys.argv[2]))
    sys.exit(1)
got = (magic, storage != 0, update != 0, message != 0, dialog != 0, item)
want = (b"DFL1", True, True, True, True, 1)
ok = got == want and sys.argv[2] == "0"
print("PASS" if ok else "FAIL: got %r, want %r, exit status %s" % (got, want, sys.argv[2]))
sys.exit(0 if ok else 1)

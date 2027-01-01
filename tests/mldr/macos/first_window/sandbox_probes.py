#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Planted defects in guest.sb: sandbox_test.py must fail with each, and in the row that is named. Same arguments as sandbox_test.py."""
import os, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.realpath(__file__))
PROBES = [ # text, replacement, the row that must fail
    ("(deny file-write* file-read* file-ioctl)", "(deny file-write* file-ioctl)", "FAIL: read: refused with it"),
    ("(deny file-write* file-read* file-ioctl)", "(deny file-read* file-ioctl)", "FAIL: make: refused with it"),
    ('(literal "/dev/null") (literal "/dev/zero")', '(literal "/dev/null") (regex #"^/dev/tty")', "FAIL: a guest types into its terminal not with"),
    ('(subpath "/usr/lib")', '(subpath "/usr/lib") (subpath "/Library") (subpath "/private/etc")', "FAIL: read /Library"),
    ('(subpath "/usr/lib")', '(subpath "/usr/lib") (subpath "/opt")', "FAIL: stat /opt"),
    ('(path-ancestors (param "ROOT"))', '(subpath "/")', "FAIL: stat: refused with it"),
    ('(literal (param "HOMEDIR")) (literal (param "TMP")))\n', '(literal (param "HOMEDIR")))\n', "FAIL: remove its own folder: refused with it"),
    ("(deny process-exec*)", "", "FAIL: start a program"),
    ("(deny mach-lookup)", "", "FAIL: Mach service: refused"),
    (" iokit-open)", ")", "FAIL: device driver: refused"),
    ("(deny ipc-posix* ipc-sysv*)", "", "FAIL: shared memory: refused"),
    ("(allow network* (local ip) (remote ip))", "(allow network*)", "FAIL: unix socket, with the network: refused with it"),
    ('(if (not (equal? (param "FORK") "1")) (deny process-fork))', "", "FAIL: make a child: refused"),
    (" (syscall-number SYS_posix_spawn)", "", "FAIL: a child's own session: refused"),
    (" ipc-sysv*", "", "FAIL: SysV memory: refused"),
    ("(syscall-number SYS_setsid) ", "", "FAIL: leave the session: refused with it"),
    ('(allow file-read-metadata (literal "/dev/fd"))', "", "FAIL: x86_64 still reads a file in its own root"), # needs --emulators
    ("(deny process-info*)\n(allow process-info* (target self))", "(deny process-info* (target others))", "FAIL: path of another process: refused"),
    ("(deny signal)", "", "FAIL: signal: refused with it"),
    ("(deny network*)", "#f", "FAIL: network: refused with it"),
]
text, bad = open(HERE + "/guest.sb").read(), 0
for old, new, want in PROBES:
    if text.count(old) < 1: print("FAIL: not in guest.sb:", old); bad = 1; continue
    with tempfile.NamedTemporaryFile("w", suffix=".sb") as f:
        f.write(text.replace(old, new, 1)); f.flush()
        q = subprocess.run([sys.executable, "-I", HERE + "/sandbox_test.py", *sys.argv[1:], "--profile", f.name], capture_output=True, text=True)
    hit = q.returncode != 0 and want in q.stdout
    bad |= not hit
    print("KILLED  " if hit else "SURVIVED", old[:60], "->", new[:60], "" if hit else q.stdout[-400:] + q.stderr[-400:], flush=True)
print(len(PROBES), "probes,", "FAIL" if bad else "0 problems"); sys.exit(bad)

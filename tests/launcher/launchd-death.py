# Copyright (C) 2026 Lubos Dolezel
# SPDX-License-Identifier: GPL-3.0-or-later
"""`darling shell` reports a launchd that exits during the start, instead of timing out.

Needs an installed Darling. The prefix given must not exist; it gets a /sbin/launchd
that only exits with status 1 (the guest's /usr/bin/false), which the container's
file system puts in front of the image's.

    python3 tests/launcher/launchd-death.py /usr/local/bin/darling /path/to/new/prefix
"""
import os
import pathlib
import shutil
import subprocess
import sys
import time

darling = pathlib.Path(sys.argv[1]).resolve()
prefix = pathlib.Path(sys.argv[2]).resolve()
if prefix.exists():
    raise SystemExit(f"{prefix} exists already")
env = dict(os.environ, DPREFIX=str(prefix))
subprocess.run([darling, "prefix", "create", prefix], env=env, check=True, timeout=60)
(prefix / "sbin").mkdir(exist_ok=True)
shutil.copy(darling.parent.parent / "libexec/darling/usr/bin/false", prefix / "sbin/launchd")

failed = False
start = time.monotonic()
result = subprocess.run([darling, "shell", "/bin/echo", "up"], env=env, capture_output=True, text=True, timeout=120)
elapsed = time.monotonic() - start


def check(label, ok):
    global failed
    print("PASS" if ok else "FAIL", label)
    failed |= not ok


check("the launcher fails", result.returncode != 0)
check("it says that launchd exited", "launchd exited with status 1" in result.stderr)
check(f"it does not wait for the timeout ({elapsed:.1f} s)", elapsed < 30)
log = prefix / "private/var/log/dserver.log"
check("the server log says so too", log.exists() and "launchd exited with status 1" in log.read_text())
if failed:
    print(result.stderr, file=sys.stderr)
subprocess.run([darling, "shutdown"], env=env, timeout=60, stderr=subprocess.DEVNULL)
sys.exit(1 if failed else 0)

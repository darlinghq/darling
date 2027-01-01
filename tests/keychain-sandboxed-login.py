#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
#
# Integration test: a sandboxed application that is the first to need the keychain of a
# new prefix gets the login keychain without a prompt.
#
# usage: python3 tests/keychain-sandboxed-login.py <bindir> [arch ...]
#
# <bindir> holds the guest program built from tests/src/keychain_sandboxed_login.c as
# keychain_sandboxed_login.<arch> (default archs: x86_64). The driver signs a copy with
# the App Sandbox entitlement using adhoc-sign (found through $ADHOC_SIGN, then
# $DARLING_BUILD/src/buildtools/adhoc-sign, then PATH) and runs it in a new prefix below
# $TMPDIR, which it removes afterwards.
import os
import pwd
import shutil
import subprocess
import sys
import tempfile

if len(sys.argv) < 2:
    print("usage: keychain-sandboxed-login.py <bindir> [arch ...]")
    sys.exit(2)
bindir = os.path.abspath(sys.argv[1])
archs = sys.argv[2:] or ["x86_64"]

signer = os.environ.get("ADHOC_SIGN")
if not signer and os.environ.get("DARLING_BUILD"):
    signer = os.path.join(os.environ["DARLING_BUILD"], "src/buildtools/adhoc-sign")
signer = signer or shutil.which("adhoc-sign")
if not signer or not os.access(signer, os.X_OK) or shutil.which("darling") is None:
    print("SKIP: adhoc-sign and darling are needed")
    sys.exit(0)

failures = 0
user = pwd.getpwuid(os.getuid()).pw_name

for arch in archs:
    work = tempfile.mkdtemp(prefix="keychain-sb-", dir=os.environ.get("TMPDIR"))
    prefix = os.path.join(work, "prefix")
    env = dict(os.environ, DPREFIX=prefix)
    out = os.path.join(work, "out.txt")

    def guest(*command):
        with open(out, "w") as f:
            subprocess.run(["timeout", "-s", "KILL", "300", "darling", *command], env=env,
                           stdin=subprocess.DEVNULL, stdout=f, stderr=subprocess.STDOUT)
        return open(out).read()

    try:
        guest("shell", "/usr/bin/true")
        guest("shutdown")
        # A new prefix links the user's folders to the host's; the test must not see them.
        home = os.path.join(prefix, "Users", user)
        for name in os.listdir(home):
            path = os.path.join(home, name)
            if os.path.islink(path):
                os.unlink(path)
                os.mkdir(path)
        exe = os.path.join(work, f"keychain_sandboxed_login.{arch}")
        shutil.copy(os.path.join(bindir, f"keychain_sandboxed_login.{arch}"), exe)
        plist = os.path.join(work, "entitlements.plist")
        with open(plist, "w") as f:
            f.write('<?xml version="1.0" encoding="UTF-8"?>\n<plist version="1.0"><dict>'
                    '<key>com.apple.security.app-sandbox</key><true/></dict></plist>\n')
        subprocess.run([signer, f"--entitlements={plist}", exe], check=True)
        assert not os.path.exists(os.path.join(home, "Library/Keychains/login.keychain-db"))
        text = guest("shell", "/Volumes/SystemRoot" + exe)
        ok = "ALL PASSED" in text and "FAIL" not in text
        print(("PASS: " if ok else "FAIL: ") + arch + ("" if ok else f": {text.strip()[-400:]!r}"))
        failures += not ok
    finally:
        guest("shutdown")
        shutil.rmtree(work, ignore_errors=True)

print("FAILED %d" % failures if failures else "ALL PASSED")
sys.exit(1 if failures else 0)

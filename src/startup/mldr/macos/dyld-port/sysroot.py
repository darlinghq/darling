#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Builds a header sysroot from Darling's SDK tree, a farm of symlinks into its submodules, re-pointed at our checkouts in EXT.
Usage: sysroot.py EXT SYSROOT. Writes only under SYSROOT; prints the link counts and the repos we did not fetch."""
import collections, os, sys

ext, out = (os.path.abspath(a) for a in sys.argv[1:3])
darling = os.path.join(ext, "darling")
sdk_inc = os.path.join(darling, "Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include")
dst_inc = os.path.join(out, "usr/include")
resolved, missing = 0, collections.Counter()

def resolve(path):
    """Follows symlinks one component at a time; a link into Darling's submodule dir goes to our checkout instead."""
    cur = darling
    for comp in os.path.relpath(path, darling).split("/"):
        cur = os.path.join(cur, comp)
        if os.path.islink(cur):
            raw = os.readlink(cur)
            assert not os.path.isabs(raw), f"absolute symlink target in the fetched tree: {cur} -> {raw}"
            t = os.path.normpath(os.path.join(os.path.dirname(cur), raw))
            sub = os.path.relpath(t, os.path.join(darling, "src/external"))
            cur = t if sub.startswith("..") else os.path.join(ext, sub)
    return cur

def place(real, dst):
    global resolved
    if os.path.lexists(dst): os.remove(dst)
    os.symlink(real, dst)
    resolved += 1

for root, dirs, files in os.walk(sdk_inc):
    rel_root = os.path.relpath(root, sdk_inc)
    os.makedirs(os.path.join(dst_inc, rel_root), exist_ok=True)
    for name in dirs + files:
        src = os.path.join(root, name)
        dst = os.path.normpath(os.path.join(dst_inc, rel_root, name))
        if not os.path.islink(src):
            if os.path.isfile(src): place(src, dst)
            continue
        raw = os.readlink(src)
        assert not os.path.isabs(raw), f"absolute symlink target in the fetched tree: {src} -> {raw}"
        rel = os.path.relpath(os.path.normpath(os.path.join(os.path.dirname(src), raw)), darling)
        parts = rel.split("/")
        if rel.startswith("..") or len(parts) < 2:
            missing["outside"] += 1
        elif "usr/include/" in rel and parts[0] == "Developer":
            place(os.path.join(dst_inc, rel.split("usr/include/", 1)[1]), dst)  # stays inside the sysroot
        elif parts[:2] == ["src", "external"] and len(parts) > 3:
            real = os.path.join(ext, parts[2], *parts[3:])
            if os.path.exists(real): place(real, dst)
            else: missing[parts[2]] += 1
        elif parts[0] == "basic-headers" or parts[0] == "src":
            real = resolve(os.path.join(darling, rel))
            if os.path.exists(real): place(real, dst)
            else: missing["/".join(parts[:2])] += 1
        else:
            missing["/".join(parts[:2])] += 1
print(f"resolved {resolved}, missing {sum(missing.values())}")
for k, v in missing.most_common(): print(f"  missing {k}: {v}")
